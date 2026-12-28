// Mapa de voces (Etapa 10): lo que ha cantado la voz en los últimos segundos y lo que cantan las armonías, con los acordes encima.
#pragma once

#include "../plugin/PluginProcessor.h"

#include <deque>

class VoiceMap : public juce::Component
{
public:
    explicit VoiceMap (VocalChiefProcessor& p) : processor (p) { setInterceptsMouseClicks (false, false); }
    /** Toma una muestra de lo que suena. Lo llama la ventana 20 veces por segundo. */
    void refresh();
    void paint (juce::Graphics&) override;

private:
    struct Moment { double at; float lead; std::array<int, (size_t) vc::numVoices> voice; juce::String chord; };
    static constexpr double seconds = 8.0;
    VocalChiefProcessor& processor;
    std::deque<Moment> past;
    float low = 52.0f, high = 76.0f;
};
