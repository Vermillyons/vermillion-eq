#pragma once
#include <array>
namespace ve
{
struct Preset { const char *group, *name; std::array<float, 4> gain; std::array<int, 4> choice; float input, drive, colour; int lowCut, highCut; float output; };
inline const std::array<Preset, 15> presets { {
    { "Vocals", "Modern Vocal Colour", { -2, 1, 2.5f, 4.5f },     { 2, 1, 1, 1 }, 2, 35, 60, 3, 0, -3.3f },
    { "Vocals", "Dark R&B",            { 1.5f, 3, -1.5f, -2.5f }, { 2, 1, 2, 0 }, 3, 50, 70, 2, 1, -2.1f },
    { "Vocals", "Open Lead Vocal",     { -3, -1, 2, 6 },          { 2, 0, 2, 2 }, 1, 20, 40, 3, 0, -0.7f },
    { "Vocals", "Warm Presence",       { 0, 2.5f, 2.5f, 1 },      { 2, 1, 2, 0 }, 3, 45, 65, 2, 0, -3.9f },
    { "Vocals", "Smooth Highs",        { 0, 1, -2, 3 },           { 1, 1, 2, 2 }, 0, 25, 45, 2, 0, 1.2f },
    { "Vocals", "Vocal Body",          { 1, 4, 0.5f, 1.5f },      { 2, 1, 1, 1 }, 2, 40, 55, 2, 0, -2.8f },
    { "Drums",  "Punchy Drums",        { 4, -2, 2.5f, 2 },        { 2, 1, 1, 0 }, 3, 45, 70, 1, 0, -4.3f },
    { "Drums",  "Weight and Snap",     { 5.5f, 1, 3, 3.5f },      { 1, 0, 2, 0 }, 2, 30, 55, 1, 0, -4.5f },
    { "Drums",  "Drum Bus Colour",     { 2, 1.5f, 1, 1.5f },      { 2, 0, 0, 1 }, 5, 65, 100, 1, 0, -5.5f },
    { "Synths", "Wide and Open",       { -1, 0, 1.5f, 7 },        { 1, 0, 0, 2 }, 0, 20, 50, 1, 0, -0.4f },
    { "Synths", "Thick Synth",         { 2, 5, 1, 0 },            { 2, 1, 0, 1 }, 4, 60, 85, 1, 0, -5.4f },
    { "Synths", "Analog Warmth",       { 2, 2.5f, -1, -2 },       { 2, 1, 0, 0 }, 5, 70, 100, 1, 2, -3.8f },
    { "Mixing", "Mix Bus Polish",      { 1, 0.5f, 1, 2 },         { 1, 0, 0, 1 }, 1, 25, 50, 1, 0, -1.5f },
    { "Mixing", "Mastering Balance",   { 0.8f, -0.5f, 0.6f, 1.2f },{ 1, 0, 0, 2 }, 0, 10, 20, 1, 0, 0.6f },
    { "Mixing", "Subtle Colour",       { 0.5f, 0.5f, 0, 0.8f },   { 1, 0, 0, 2 }, 2, 35, 100, 0, 0, -2.5f },
} };
}
