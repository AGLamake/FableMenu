#pragma once

class CEngineWeatherSettings {
};

extern CEngineWeatherSettings* WeatherSettings;

CEngineWeatherSettings* __fastcall HookEngineWeatherConstructor(CEngineWeatherSettings* ptr);

void InitializeWeatherControl();
bool WeatherControlAvailable();
void SetWeatherMode(int kind, int mode);
