#include "..\framework.h"
#include "IniReader.h"
#include <iostream>
#include <Windows.h>
using namespace std;
#pragma warning(disable:4996)
EXTERN_C IMAGE_DOS_HEADER __ImageBase;
static auto& Cache()
{
	// Settings can read the INI during DLL initialization.
	static std::map<std::string, std::map<std::string, std::map<std::string, std::string>>> cache;
	return cache;
}

CIniReader::CIniReader(char* szFileName)
{
	char			moduleName[MAX_PATH];
	char			dllPath[MAX_PATH];
	char			iniName[MAX_PATH];
	char*			tempPointer;

	GetModuleFileName((HINSTANCE)&__ImageBase, moduleName, MAX_PATH);
	tempPointer = strrchr(moduleName, '.');
	*tempPointer = '\0';
	tempPointer = strrchr(moduleName, '\\');
	strncpy(iniName, tempPointer + 1, 255);
	strcat(iniName, ".ini");
	strncpy(dllPath, moduleName, (tempPointer - moduleName + 1));
	dllPath[tempPointer - moduleName + 1] = '\0';
	if (strcmp(szFileName, "") == 0) //if (szFileName == "")
	{
	strcat(dllPath, iniName);
	} else {
	strcat(dllPath, szFileName);
	}

 memset(m_szFileName, 0x00, 255);
 memcpy(m_szFileName, dllPath, strlen(dllPath));
}
int CIniReader::ReadInteger(char* szSection, char* szKey, int iDefaultValue)
{
 int iResult = GetPrivateProfileInt(szSection,  szKey, iDefaultValue, m_szFileName); 
 return iResult;
}
float CIniReader::ReadFloat(char* szSection, char* szKey, float fltDefaultValue)
{
 char szResult[255];
 char szDefault[255];
 float fltResult;
 _snprintf(szDefault, 255, "%f",fltDefaultValue);
 GetPrivateProfileString(szSection,  szKey, szDefault, szResult, 255, m_szFileName); 
 fltResult = (float)atof(szResult);
 return fltResult;
}
bool CIniReader::ReadBoolean(char* szSection, char* szKey, bool bolDefaultValue)
{
 char szResult[255];
 char szDefault[255];
 bool bolResult;
 _snprintf(szDefault, 255, "%s", bolDefaultValue ? "True" : "False");
 GetPrivateProfileString(szSection, szKey, szDefault, szResult, 255, m_szFileName); 
 bolResult =  (strcmp(szResult, "True") == 0 || 
		strcmp(szResult, "true") == 0) ? true : false;
 return bolResult;
}
std::string CIniReader::ReadString(const char* szSection, const char* szKey, const char* szDefaultValue)
{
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
void CIniReader::WriteInteger(char* szSection, char* szKey, int iValue)
{
	char szValue[255];
	_snprintf(szValue, 255, "%d", iValue);
	WritePrivateProfileString(szSection, szKey, szValue, m_szFileName);
}
void CIniReader::WriteFloat(char* szSection, char* szKey, float fltValue)
{
	char szValue[255];
	_snprintf(szValue, 255, "%f", fltValue);
	WritePrivateProfileString(szSection, szKey, szValue, m_szFileName);
}
void CIniReader::WriteBoolean(char* szSection, char* szKey, bool bolValue)
{
	char szValue[255];
	_snprintf(szValue, 255, "%s", bolValue ? "True" : "False");
	WritePrivateProfileString(szSection, szKey, szValue, m_szFileName);
}
void CIniReader::WriteString(char* szSection, char* szKey, char* szValue)
{
	Cache()[m_szFileName][szSection][szKey] = szValue;
	WritePrivateProfileString(szSection, szKey, szValue, m_szFileName);
}
bool CIniReader::Exists()
{
	return GetFileAttributesA(m_szFileName) != INVALID_FILE_ATTRIBUTES;
}
void CIniReader::ClearCache()
{
	Cache().clear();
}