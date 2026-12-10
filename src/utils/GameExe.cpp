#include "GameExe.h"
#include "../gui/log.h"
#include <Windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace GameExe {

namespace {

const uintptr_t imageBase = 0x400000;
const DWORD imageSize = 0x106C000;
// up to the last address dllmain writes to
const DWORD usedSize = 0xF76000;
const DWORD buildTime = 0x42D7DBDF;

struct Site {
	uintptr_t address;
	std::vector<uint8_t> bytes;
};

// What dllmain patches. Only the opcodes of calls are compared, another mod
// may have put its own target there.
const Site sites[] = {
	{ 0x4162E3, { 0xE8 } },
	{ 0x4A5DFB, { 0xE8 } },
	{ 0x69B7F4, { 0xE8 } },
	{ 0x69EAEE, { 0xE8 } },
	{ 0xB5237F, { 0xE8 } },
	// CInputProcessCameraLookAround::Update in the vtable
	{ 0x1237A00, { 0x90, 0xD7, 0x68, 0x00 } },
	// fild dword ptr
	{ 0x416779, { 0xDB, 0x05 } },
	{ 0x4C9920, { 0x51, 0x55, 0x56, 0x57 } },
	// push
	{ 0xAB5786, { 0x6A } },
};

bool checked = false;
std::string problem;

template <typename... Args>
std::string Format(const char* format, Args... args)
{
	char text[128];
	snprintf(text, sizeof(text), format, args...);
	return text;
}

std::string FindProblem()
{
	const uintptr_t base = (uintptr_t)GetModuleHandleW(nullptr);
	if (base != imageBase)
		return Format("loaded at 0x%X, expected 0x%X", (unsigned)base, (unsigned)imageBase);

	const IMAGE_DOS_HEADER* dos = (const IMAGE_DOS_HEADER*)base;
	const IMAGE_NT_HEADERS* nt = (const IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
	if (nt->OptionalHeader.SizeOfImage < usedSize)
		return Format("image size 0x%X, expected 0x%X", nt->OptionalHeader.SizeOfImage, imageSize);

	for (const Site& site : sites)
	{
		if (memcmp((const void*)site.address, site.bytes.data(), site.bytes.size()) != 0)
			return Format("different code at 0x%X", (unsigned)site.address);
	}

	// repacked and patched copies of the same game are fine
	if (nt->FileHeader.TimeDateStamp != buildTime || nt->OptionalHeader.SizeOfImage != imageSize)
		LogWarning("Unknown Fable.exe with familiar code: build 0x%08X, image size 0x%X",
			nt->FileHeader.TimeDateStamp, nt->OptionalHeader.SizeOfImage);
	return "";
}

}

bool Check()
{
	problem = FindProblem();
	checked = true;
	return Supported();
}

bool Supported()
{
	return checked && problem.empty();
}

const std::string& Problem()
{
	return problem;
}

}
