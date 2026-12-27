// MASTER LINK: receptor común de los plugins Blackpanda. C++17 sin JUCE. Protocolo en MasterLink/PROTOCOLO.md.
// Original en MasterLink/receptor; los plugins llevan una copia idéntica.
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace masterlink
{
inline constexpr int protocolVersion = 1, firstPort = 47800, numPorts = 16;

/** La escala de Live. `mask`: 12 bits relativos a la tónica. */
struct Key
{
    bool received = false, scaleMode = false;
    int root = 0, mask = 0;
};

struct Section { std::string name; double beat = -1.0; };

struct Info
{
    std::string scaleName, tuningName, songName, songPath, sceneName;
    double a4 = 440.0;
    int scene = -1;
    std::vector<Section> locators, scenes;
};

class Receiver
{
public:
    /** El receptor de este plugin: uno por DLL, compartido por sus instancias. Se cierra con la última. */
    static std::shared_ptr<Receiver> shared();

    Receiver();
    ~Receiver();
    Receiver (const Receiver&) = delete;
    Receiver& operator= (const Receiver&) = delete;

    //== Cualquier hilo, también el de audio: ni bloquea ni reserva.
    Key key() const noexcept;
    /** Hay un MASTER LINK enviando (última señal hace menos de 3 s). */
    bool alive() const noexcept;

    //== Nunca desde el audio.
    Info info() const;
    int port() const noexcept { return boundPort; }      // 0: no quedaba ninguno libre

    /** Un paquete OSC. Público para las pruebas; devuelve true si era un mensaje válido. */
    bool handle (const char* data, size_t size);

private:
    struct Pending { int revision = -1, total = 0, id = 0; std::vector<Section> items; std::vector<bool> have; int count = 0; };
    void run();

    std::atomic<uint32_t> packedKey { 0 };
    std::atomic<long long> lastHeard { -1 };
    mutable std::mutex lock;
    Info current;
    Pending pending[2];

    std::intptr_t socketHandle = -1;
    int boundPort = 0;
    bool started = false;
    std::atomic<bool> stopping { false };
    std::thread thread;
};
}
