// Programa independiente: lo que tarda cada sistema de audio en dar su lista, y en abrir el que salga por defecto. No suena nada.
#include <juce_audio_devices/juce_audio_devices.h>
#include <cstdio>

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto now = [] { return juce::Time::getMillisecondCounterHiRes(); };
    {
        juce::AudioDeviceManager manager;
        juce::OwnedArray<juce::AudioIODeviceType> types;
        manager.createAudioDeviceTypes (types);
        for (auto* t : types)
        {
            const auto t0 = now();
            t->scanForDevices();
            std::printf ("%-32s %6.0f ms, %d salidas, %d entradas\n", t->getTypeName().toRawUTF8(), now() - t0, t->getDeviceNames (false).size(), t->getDeviceNames (true).size());
        }
    }
    for (auto [in, out] : { std::pair { 0, 2 }, { 1, 0 }, { 1, 2 } })
    {
        juce::AudioDeviceManager manager;
        const auto t0 = now();
        const auto error = manager.initialiseWithDefaultDevices (in, out);
        const auto s = manager.getAudioDeviceSetup();
        std::printf ("abrir %d entradas y %d salidas %6.0f ms  [%s] [%s] %s\n", in, out, now() - t0, s.inputDeviceName.toRawUTF8(), s.outputDeviceName.toRawUTF8(), error.toRawUTF8());
    }
    const auto t1 = now();
    std::printf ("%d entradas MIDI                  %6.0f ms\n", juce::MidiInput::getAvailableDevices().size(), now() - t1);
}
