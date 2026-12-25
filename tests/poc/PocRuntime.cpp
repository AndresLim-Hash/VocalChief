// PoC-8: modelos neuronales con ONNX Runtime (CPU) en C++.
//  1. Mismo resultado que en Python (referencias de tools/ml/poc8_reference.py).
//  2. Coste: acordes trama a trama; ContentVec e INDEPENDENT por segundo de audio, con 1, 4 y 8 hilos.
//  3. Un hilo de audio con el HQ a 4 voces no pierde bloques mientras se ejecutan los modelos en otros hilos.
// Uso: VcPocRuntime <data/poc8> [data/models]
#include "core/voice/HqShifter.h"

#include <onnxruntime_cxx_api.h>

#define NOMINMAX
#include <windows.h>
#include <psapi.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

namespace
{
constexpr int kBins = 75, kContext = 5, kClasses = 25, kHidden = 128, kHop = 256;
constexpr double kSr = 44100.0;
int failures = 0;

double msSince (Clock::time_point t) { return std::chrono::duration<double, std::milli> (Clock::now() - t).count(); }

void check (bool ok, const char* what)
{
    std::printf ("  [%s] %s\n", ok ? "OK" : "FALLO", what);
    failures += ok ? 0 : 1;
}

std::vector<float> read (const fs::path& p)
{
    std::ifstream f (p, std::ios::binary);
    if (! f)
    {
        std::printf ("No se puede leer %s\n", p.string().c_str());
        std::exit (2);
    }
    std::vector<float> v ((size_t) fs::file_size (p) / sizeof (float));
    f.read ((char*) v.data(), (std::streamsize) (v.size() * sizeof (float)));
    return v;
}

double privateMb()
{
    PROCESS_MEMORY_COUNTERS_EX c {};
    GetProcessMemoryInfo (GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*) &c, sizeof (c));
    return (double) c.PrivateUsage / 1e6;
}

double percentile (std::vector<double> v, double p)
{
    std::sort (v.begin(), v.end());
    return v[std::min (v.size() - 1, (size_t) (p * (double) v.size()))];
}

struct Model
{
    Ort::Session session { nullptr };
    std::vector<std::string> in, out;
    std::vector<const char*> inPtr, outPtr;
    Ort::MemoryInfo mem = Ort::MemoryInfo::CreateCpu (OrtArenaAllocator, OrtMemTypeDefault);

    Model (Ort::Env& env, const fs::path& p, int threads)
    {
        Ort::SessionOptions o;
        o.SetIntraOpNumThreads (threads);
        o.SetInterOpNumThreads (1);
        o.SetGraphOptimizationLevel (GraphOptimizationLevel::ORT_ENABLE_ALL);
        o.AddConfigEntry ("session.intra_op.allow_spinning", "0"); // no quitar CPU al DAW entre operaciones
        session = Ort::Session (env, p.c_str(), o);
        Ort::AllocatorWithDefaultOptions a;
        for (size_t i = 0; i < session.GetInputCount(); ++i)
            in.push_back (session.GetInputNameAllocated (i, a).get());
        for (size_t i = 0; i < session.GetOutputCount(); ++i)
            out.push_back (session.GetOutputNameAllocated (i, a).get());
        for (auto& s : in)
            inPtr.push_back (s.c_str());
        for (auto& s : out)
            outPtr.push_back (s.c_str());
    }

    Ort::Value tensor (std::vector<float>& v, std::vector<int64_t> shape, size_t offset = 0)
    {
        size_t n = 1;
        for (auto d : shape)
            n *= (size_t) d;
        return Ort::Value::CreateTensor<float> (mem, v.data() + offset, n, shape.data(), shape.size());
    }

    std::vector<Ort::Value> run (std::vector<Ort::Value>& inputs)
    {
        return session.Run (Ort::RunOptions { nullptr }, inPtr.data(), inputs.data(), inputs.size(), outPtr.data(), outPtr.size());
    }
};

struct Diff
{
    double maxAbs = 0.0, relRms = 0.0;
};

Diff compare (const float* a, const std::vector<float>& ref)
{
    double worst = 0, e = 0, r = 0;
    for (size_t i = 0; i < ref.size(); ++i)
    {
        const double d = (double) a[i] - ref[i];
        worst = std::max (worst, std::abs (d));
        e += d * d;
        r += (double) ref[i] * ref[i];
    }
    return { worst, std::sqrt (e / std::max (r, 1e-12)) };
}

struct Data
{
    std::vector<float> voice16k, content, lead, f0, indContent, indPitch, indLevel, indEnv, spec, logits;
    int64_t cvFrames, frames;
    double seconds;
};

std::vector<Ort::Value> runContent (Model& m, Data& d)
{
    std::vector<Ort::Value> in;
    in.push_back (m.tensor (d.voice16k, { 1, (int64_t) d.voice16k.size() }));
    return m.run (in);
}

std::vector<Ort::Value> runVoice (Model& m, Data& d, int64_t& singer)
{
    const int64_t one = 1;
    std::vector<Ort::Value> in;
    in.push_back (m.tensor (d.indContent, { 1, d.frames, 768 }));
    in.push_back (m.tensor (d.indPitch, { 1, d.frames, 2 }));
    in.push_back (m.tensor (d.indLevel, { 1, d.frames, 1 }));
    in.push_back (Ort::Value::CreateTensor<int64_t> (m.mem, &singer, 1, &one, 1));
    return m.run (in);
}

/** Una trama de acordes; el estado se actualiza en `state`. */
void runChord (Model& m, Data& d, size_t frame, std::vector<float>& state, float* logits)
{
    std::vector<Ort::Value> in;
    in.push_back (m.tensor (d.spec, { 1, kContext, kBins }, frame * kBins));
    in.push_back (m.tensor (state, { 1, 1, kHidden }));
    auto out = m.run (in);
    if (logits != nullptr)
        std::copy_n (out[0].GetTensorData<float>(), kClasses, logits);
    std::copy_n (out[1].GetTensorData<float>(), kHidden, state.data());
}

struct AudioResult
{
    double p50, p999, worst;
    int late, blocks;
};

/** Hilo de audio simulado: HQ a 4 voces en bloques de 256 muestras a ritmo real. Cuenta los bloques que no terminan antes
    de que toque el siguiente, contando también lo que tarde Windows en despertar el hilo. */
AudioResult audioThread (Data& d, double secs, const std::function<void (std::atomic<bool>&)>& load)
{
    std::atomic<bool> stop { false };
    std::thread worker;
    if (load)
        worker = std::thread ([&] { SetThreadPriority (GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); load (stop); });
    std::vector<double> took;
    int late = 0;
    std::thread audio ([&] {
        SetThreadPriority (GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
        vc::HqShifter hq;
        hq.prepare (kSr, vc::HqShifter::Quality::Short);
        const float semis[4] = { -5.0f, 3.0f, 4.0f, 7.0f };
        for (int v = 0; v < 4; ++v)
            hq.setVoice (v, true, semis[v]);
        std::vector<std::vector<float>> y (4, std::vector<float> (kHop));
        float* outs[4] = { y[0].data(), y[1].data(), y[2].data(), y[3].data() };
        const int blocks = (int) (secs * kSr / kHop);
        took.reserve ((size_t) blocks);
        const auto period = std::chrono::duration_cast<Clock::duration> (std::chrono::duration<double> (kHop / kSr));
        const auto t0 = Clock::now() + std::chrono::milliseconds (500); // que la carga ya esté en marcha
        for (int b = 0; b < blocks; ++b)
        {
            const auto due = t0 + b * period;
            while (Clock::now() + std::chrono::microseconds (1500) < due)
                Sleep (1);
            while (Clock::now() < due)
                YieldProcessor();
            const size_t at = (size_t) b % (d.lead.size() / kHop);
            hq.setF0Hint (d.f0[at]);
            hq.process (d.lead.data() + at * kHop, outs, kHop);
            took.push_back (msSince (due));
            late += took.back() > 1000.0 * kHop / kSr ? 1 : 0;
        }
    });
    audio.join();
    stop = true;
    if (worker.joinable())
        worker.join();
    return { percentile (took, 0.5), percentile (took, 0.999), *std::max_element (took.begin(), took.end()), late, (int) took.size() };
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::printf ("Uso: VcPocRuntime <data/poc8> [data/models]\n");
        return 1;
    }
    SetConsoleOutputCP (CP_UTF8);
    timeBeginPeriod (1);
    const fs::path dir (argv[1]), models (argc > 2 ? argv[2] : "data/models");
    Data d { read (dir / "voz_16k.f32"), read (dir / "contenido.f32"), read (dir / "lead_44k.f32"), read (dir / "lead_f0.f32"),
             read (dir / "ind_contenido.f32"), read (dir / "ind_tono.f32"), read (dir / "ind_nivel.f32"),
             read (dir / "ind_envolvente.f32"), read (dir / "acordes_espectro.f32"), read (dir / "acordes_logits.f32"), 0, 0, 0 };
    d.cvFrames = (int64_t) d.content.size() / 768;
    d.frames = (int64_t) d.f0.size();
    d.seconds = (double) d.lead.size() / kSr;
    int64_t singer = 4;

    try
    {
        Ort::Env env (ORT_LOGGING_LEVEL_ERROR, "poc8");
        std::printf ("ONNX Runtime %s, %u hilos lógicos\n\n", Ort::GetVersionString().c_str(), std::thread::hardware_concurrency());

        std::printf ("1. Acordes, trama a trama, 1 hilo\n");
        double mb = privateMb();
        auto t = Clock::now();
        Model chords (env, models / "acordes.onnx", 1);
        std::printf ("  Carga: %.0f ms, %.0f MB\n", msSince (t), privateMb() - mb);
        {
            const size_t n = d.logits.size() / kClasses;
            std::vector<float> state (kHidden, 0.0f), got (d.logits.size());
            std::vector<double> ms;
            size_t same = 0;
            for (size_t i = 0; i < n; ++i)
            {
                t = Clock::now();
                runChord (chords, d, i, state, got.data() + i * kClasses);
                ms.push_back (msSince (t));
                const auto arg = [i] (const std::vector<float>& v) {
                    const auto b = v.begin() + (std::ptrdiff_t) (i * kClasses);
                    return std::max_element (b, b + kClasses) - b;
                };
                same += arg (got) == arg (d.logits) ? 1u : 0u;
            }
            const auto e = compare (got.data(), d.logits);
            std::printf ("  Por trama: mediana %.3f ms, p99 %.3f, máximo %.3f\n", percentile (ms, 0.5), percentile (ms, 0.99), percentile (ms, 1.0));
            std::printf ("  Diferencia con Python: máxima %.2g; mismo acorde en %zu de %zu\n", e.maxAbs, same, n);
            check (e.maxAbs < 1e-2 && same == n, "acordes: mismo resultado que en Python");
        }

        std::printf ("\n2. INDEPENDENT, %.0f s de voz\n", d.seconds);
        std::printf ("  Hilos | ContentVec (s) | Envolvente, 1 voz (s) | Total 4 voces (s) | Veces más rápido que el tiempo real\n");
        for (int threads : { 1, 4, 8 })
        {
            mb = privateMb();
            t = Clock::now();
            Model content (env, models / "contentvec" / "contentvec.onnx", threads), voice (env, models / "independent" / "independent.onnx", threads);
            const double loadMs = msSince (t);
            double c = 1e9, v = 1e9;
            for (int rep = 0; rep < (threads == 1 ? 1 : 3); ++rep)
            {
                t = Clock::now();
                auto o = runContent (content, d);
                c = std::min (c, msSince (t) / 1000);
                t = Clock::now();
                auto w = runVoice (voice, d, singer);
                v = std::min (v, msSince (t) / 1000);
                if (rep == 0 && threads != 1)
                    continue;
                if (threads == 1)
                {
                    const bool shapes = o[0].GetTensorTypeAndShapeInfo().GetElementCount() == d.content.size()
                                     && w[0].GetTensorTypeAndShapeInfo().GetElementCount() == d.indEnv.size();
                    check (shapes, "tamaños de salida");
                    if (shapes)
                    {
                        const auto ec = compare (o[0].GetTensorData<float>(), d.content), ev = compare (w[0].GetTensorData<float>(), d.indEnv);
                        std::printf ("  Diferencia con Python: ContentVec %.2g (relativa), envolvente %.2g dB como máximo\n", ec.relRms, ev.maxAbs * 4.343);
                        check (ec.relRms < 1e-3 && ev.maxAbs * 4.343 < 0.05, "INDEPENDENT: mismo resultado que en Python");
                    }
                }
            }
            std::printf ("  %5d | %14.2f | %21.2f | %17.2f | %.1f   (carga %.0f ms, %.0f MB tras ejecutar)\n", threads, c, v, c + 4 * v,
                         d.seconds / (c + 4 * v), loadMs, privateMb() - mb);
        }

        std::printf ("\n3. HQ, 4 voces, 1 hilo\n");
        {
            vc::HqShifter hq;
            hq.prepare (kSr, vc::HqShifter::Quality::Short);
            for (int v = 0; v < 4; ++v)
                hq.setVoice (v, true, (float) (v * 3 - 5));
            std::vector<std::vector<float>> y (4, std::vector<float> (kHop));
            float* outs[4] = { y[0].data(), y[1].data(), y[2].data(), y[3].data() };
            t = Clock::now();
            for (size_t b = 0; b < d.f0.size(); ++b)
            {
                hq.setF0Hint (d.f0[b]);
                hq.process (d.lead.data() + b * kHop, outs, kHop);
            }
            const double s = msSince (t) / 1000;
            std::printf ("  %.2f s para %.0f s de voz: %.1f veces más rápido que el tiempo real\n", s, d.seconds, d.seconds / s);
        }

        std::printf ("\n4. Hilo de audio (HQ a 4 voces, bloques de 256 = %.1f ms) con los modelos en marcha\n", 1000.0 * kHop / kSr);
        Model content (env, models / "contentvec" / "contentvec.onnx", 4), voice (env, models / "independent" / "independent.onnx", 4);
        const auto report = [] (const char* name, const AudioResult& r) {
            std::printf ("  %-24s mediana %.2f ms, p99,9 %.2f, máximo %.2f; tarde %d de %d\n", name, r.p50, r.p999, r.worst, r.late, r.blocks);
        };
        const auto base = audioThread (d, 12, nullptr);
        report ("Sin modelos", base);
        const auto withChords = audioThread (d, 12, [&] (std::atomic<bool>& stop) {
            std::vector<float> state (kHidden, 0.0f);
            for (size_t i = 0; ! stop; i = (i + 1) % 1000)
            {
                runChord (chords, d, i, state, nullptr);
                Sleep (23);
            }
        });
        report ("Con acordes", withChords);
        const auto withVoice = audioThread (d, 12, [&] (std::atomic<bool>& stop) {
            while (! stop)
            {
                runContent (content, d);
                for (int v = 0; v < 4 && ! stop; ++v)
                    runVoice (voice, d, singer);
            }
        });
        report ("Con INDEPENDENT, 4 hilos", withVoice);
        check (withChords.late <= base.late, "los acordes no hacen perder bloques");
        check (withVoice.late <= base.late, "INDEPENDENT no hace perder bloques");
    }
    catch (const Ort::Exception& e)
    {
        std::printf ("ONNX Runtime: %s\n", e.what());
        return 2;
    }
    timeEndPeriod (1);
    std::printf ("\n%s\n", failures == 0 ? "Todo correcto." : "Hay fallos.");
    return failures == 0 ? 0 : 1;
}
