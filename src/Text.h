#pragma once

#include <JuceHeader.h>

// Vietnamese UI text: source files are UTF-8, so literals must be decoded as UTF-8
// (a plain const char* is treated as ASCII by juce::String).
inline juce::String operator""_vi (const char* s, size_t n)
{
    return juce::String::fromUTF8 (s, (int) n);
}
