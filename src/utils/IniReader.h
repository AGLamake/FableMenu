#ifndef INIREADER_H
#define INIREADER_H
#include <string>
#include <map>
class CIniReader
{
public:
 CIniReader(char* szFileName); 
 int ReadInteger(char* szSection, char* szKey, int iDefaultValue);
 float ReadFloat(char* szSection, char* szKey, float fltDefaultValue);
 bool ReadBoolean(char* szSection, char* szKey, bool bolDefaultValue);
 std::string ReadString(const char* szSection, const char* szKey, const char* szDefaultValue);
 void WriteInteger(char* szSection, char* szKey, int iValue);
 void WriteFloat(char* szSection, char* szKey, float fltValue);
 void WriteBoolean(char* szSection, char* szKey, bool bolValue);
 void WriteString(char* szSection, char* szKey, char* szValue);
 static void ClearCache();
 bool Exists();
private:
  char m_szFileName[255];
};
#endif//INIREADER_H