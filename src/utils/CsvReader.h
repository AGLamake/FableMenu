#pragma once

#include <fstream>
#include <string>
#include <vector>

class CCsvReader {
private:
	std::string m_fileName;
	std::ifstream m_csvFile;

public:
	// full path
	explicit CCsvReader(const std::string& fileName);
	bool OpenCsv();
	std::vector<std::string> ReadLine();
};
