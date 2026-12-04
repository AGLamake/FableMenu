#pragma once

enum class WeatherMode { Automatic, Off, On };

class WeatherOverride {
public:
    void Apply(WeatherMode mode, float& strength, bool& enabled) {
        if (mode == WeatherMode::Automatic) {
            if (active) {
                strength = savedStrength;
                enabled = savedEnabled;
                active = false;
            }
            return;
        }
        if (!active) {
            savedStrength = strength;
            savedEnabled = enabled;
            active = true;
        }
        strength = mode == WeatherMode::On ? 1.0f : 0.0f;
        enabled = true;
    }
private:
    bool active = false;
    bool savedEnabled = false;
    float savedStrength = 0.0f;
};
