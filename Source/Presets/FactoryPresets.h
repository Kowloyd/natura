// NATURA — factory presets, designed per sound engine (parameter overrides on top of the Init state).
#pragma once
#include <string>
#include <utility>
#include <vector>

struct FactoryPreset
{
    const char* name;
    const char* category;
    std::vector<std::pair<std::string, float>> values;   // parameter id → real value (choices: index)
};

const std::vector<FactoryPreset>& factoryPresets();
