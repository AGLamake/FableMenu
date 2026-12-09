#include "EngineWeather.h"
#include "..\core.h"
#include "WeatherControl.h"
#include <atomic>

CEngineWeatherSettings* WeatherSettings;

CEngineWeatherSettings* __fastcall HookEngineWeatherConstructor(CEngineWeatherSettings* ptr)
{
	CEngineWeatherSettings* ret = CallMethodAndReturn<CEngineWeatherSettings*, 0xB50FB0, CEngineWeatherSettings*>(ptr);
	WeatherSettings = ret;
	return ret;
}
namespace {
std::atomic<int> modes[3];
bool available = false;
void* currentRenderer = nullptr;
WeatherOverride rainOverride;
WeatherOverride snowOverride;
WeatherOverride mistOverride;

void __fastcall WeatherUpdate(void* renderer, void*, bool update)
{
    if (renderer != currentRenderer) {
        currentRenderer = renderer;
        rainOverride = WeatherOverride();
        snowOverride = WeatherOverride();
        mistOverride = WeatherOverride();
    }
    auto* p = static_cast<unsigned char*>(renderer);
    rainOverride.Apply(static_cast<WeatherMode>(modes[0].load()),
        *reinterpret_cast<float*>(p + 0x12e8), *reinterpret_cast<bool*>(p + 0x12ec));
    snowOverride.Apply(static_cast<WeatherMode>(modes[1].load()),
        *reinterpret_cast<float*>(p + 0x12f0), *reinterpret_cast<bool*>(p + 0x12f4));
    CallMethod<0xB52B30, void*, bool>(renderer, update);
    if (p[8])
        mistOverride.Apply(static_cast<WeatherMode>(modes[2].load()),
            *reinterpret_cast<float*>(p + 0x188), *reinterpret_cast<bool*>(p + 0x5d2));
}

void __fastcall WeatherDestructor(void* renderer, void*)
{
    if (renderer == currentRenderer) currentRenderer = nullptr;
    CallMethod<0xB513B0, void*>(renderer);
}
}

void InitializeWeatherControl()
{
    if (*reinterpret_cast<unsigned int*>(0x12A2450) != 0xB52B30 ||
        *reinterpret_cast<unsigned char*>(0xB56693) != 0xE8 ||
        *reinterpret_cast<int*>(0xB56694) != 0xB513B0 - 0xB56698)
        return;
    Memory::VP::Patch(0x12A2450, &WeatherUpdate);
    Memory::VP::InjectHook(0xB56693, &WeatherDestructor);
    available = true;
}

bool WeatherControlAvailable() { return available; }
void SetWeatherMode(int kind, int mode)
{
    if (kind >= 0 && kind < 3 && mode >= 0 && mode <= 2)
        modes[kind].store(mode);
}
