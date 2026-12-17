#include "..\framework.h"
#include "IniReader.h"
#include <Windows.h>
#include <mutex>
using namespace std;
EXTERN_C IMAGE_DOS_HEADER __ImageBase;
static auto& Cache()
{
	// Settings can read the INI during DLL initialization.
	static std::map<std::string, std::map<std::string, std::map<std::string, std::string>>> cache;
	return cache;
}
static std::mutex& CacheMutex()
{
	static std::mutex mutex;
	return mutex;
}

CIniReader::CIniReader(const char* szFileName)
{
	char			moduleName[MAX_PATH];
	char			dllPath[MAX_PATH];
	char			iniName[MAX_PATH];
	char*			tempPointer;

	GetModuleFileName((HINSTANCE)&__ImageBase, moduleName, MAX_PATH);
	tempPointer = strrchr(moduleName, '.');
	if (tempPointer)
		*tempPointer = '\0';
	tempPointer = strrchr(moduleName, '\\');
	if (!tempPointer)
		tempPointer = moduleName - 1;
	_snprintf_s(iniName, _TRUNCATE, "%s.ini", tempPointer + 1);
	tempPointer[1] = '\0';
	_snprintf_s(dllPath, _TRUNCATE, "%s%s", moduleName,
	            strcmp(szFileName, "") == 0 ? iniName : szFileName);

 strncpy_s(m_szFileName, dllPath, _TRUNCATE);
}
int CIniReader::ReadInteger(const char* szSection, const char* szKey, int iDefaultValue)
{
 int iResult = GetPrivateProfileInt(szSection,  szKey, iDefaultValue, m_szFileName); 
 return iResult;
}
float CIniReader::ReadFloat(const char* szSection, const char* szKey, float fltDefaultValue)
{
 char szResult[255];
 char szDefault[255];
 float fltResult;
 snprintf(szDefault, sizeof(szDefault), "%f",fltDefaultValue);
 GetPrivateProfileString(szSection,  szKey, szDefault, szResult, 255, m_szFileName); 
 fltResult = (float)atof(szResult);
 return fltResult;
}
bool CIniReader::ReadBoolean(const char* szSection, const char* szKey, bool bolDefaultValue)
{
 char szResult[255];
 char szDefault[255];
 bool bolResult;
 snprintf(szDefault, sizeof(szDefault), "%s", bolDefaultValue ? "True" : "False");
 GetPrivateProfileString(szSection, szKey, szDefault, szResult, 255, m_szFileName); 
 bolResult =  (strcmp(szResult, "True") == 0 || 
		strcmp(szResult, "true") == 0) ? true : false;
 return bolResult;
}
std::string CIniReader::ReadString(const char* szSection, const char* szKey, const char* szDefaultValue)
{
	std::lock_guard<std::mutex> lock(CacheMutex());
	std::map<std::string, std::map<std::string, std::string> >& fileCache = Cache()[m_szFileName];
	std::map<std::string, std::string>& sectionCache = fileCache[szSection];
	std::map<std::string, std::string>::iterator it = sectionCache.find(szKey);
	if (it != sectionCache.end())
	{
		return it->second;
	}

	// translated strings are UTF-8, 255 bytes is only ~120 Cyrillic letters
	char szResult[2048];
	memset(szResult, 0x00, sizeof(szResult));
	GetPrivateProfileStringA(szSection, szKey, szDefaultValue, szResult, sizeof(szResult), m_szFileName);
	std::string result(szResult);
	sectionCache[szKey] = result;
	return result;
}
static thread_local bool quietWrites = false;
void CIniReader::SetQuiet(bool quiet)
{
	quietWrites = quiet;
}
void CIniReader::WriteInteger(const char* szSection, const char* szKey, int iValue)
{
	char szValue[255];
	snprintf(szValue, sizeof(szValue), "%d", iValue);
	if (!quietWrites)
		WritePrivateProfileString(szSection, szKey, szValue, m_szFileName);
}
void CIniReader::WriteFloat(const char* szSection, const char* szKey, float fltValue)
{
	char szValue[255];
	snprintf(szValue, sizeof(szValue), "%f", fltValue);
	if (!quietWrites)
		WritePrivateProfileString(szSection, szKey, szValue, m_szFileName);
}
void CIniReader::WriteBoolean(const char* szSection, const char* szKey, bool bolValue)
{
	char szValue[255];
	snprintf(szValue, sizeof(szValue), "%s", bolValue ? "True" : "False");
	if (!quietWrites)
		WritePrivateProfileString(szSection, szKey, szValue, m_szFileName);
}
void CIniReader::WriteString(const char* szSection, const char* szKey, const char* szValue)
{
	std::lock_guard<std::mutex> lock(CacheMutex());
	Cache()[m_szFileName][szSection][szKey] = szValue;
	if (!quietWrites)
		WritePrivateProfileString(szSection, szKey, szValue, m_szFileName);
}
bool CIniReader::Exists()
{
	return GetFileAttributesA(m_szFileName) != INVALID_FILE_ATTRIBUTES;
}
void CIniReader::ClearCache()
{
	std::lock_guard<std::mutex> lock(CacheMutex());
	Cache().clear();
}