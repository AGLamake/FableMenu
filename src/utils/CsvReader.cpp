#include "CsvReader.h"
#include <cstring>

#ifdef _WIN32
#include <Windows.h>
#else
#error "This code is platform dependent and requires Windows."
#endif

CCsvReader::CCsvReader(const char* szFileName, bool relativeToExe) {
	if (relativeToExe) {
		// Constructing full path from executable directory
		char moduleName[MAX_PATH] = {};
		GetModuleFileNameA(NULL, moduleName, MAX_PATH);
		char* lastSlash = strrchr(moduleName, '\\');
		if (lastSlash)
			lastSlash[1] = '\0';
		m_fileName = std::string(moduleName) + szFileName;
	}
	else {
		m_fileName = szFileName;
	}
}

bool CCsvReader::OpenCsv() {
	m_csvFile.open(m_fileName);
	if (!m_csvFile.is_open())
		return false;

	// skip UTF-8 BOM
	if (m_csvFile.peek() == 0xEF) {
		char bom[3];
		m_csvFile.read(bom, 3);
		if (!(bom[1] == '\xBB' && bom[2] == '\xBF'))
			m_csvFile.seekg(0);
	}
	return true;
}

// Returns the columns of the next non-empty line, or an empty vector at the end of file.
// Fields may be quoted ("a, b"), a doubled quote inside means a literal quote.
std::vector<std::string> CCsvReader::ReadLine() {
	std::vector<std::string> columns;
	std::string line;
	while (columns.empty() && std::getline(m_csvFile, line)) {
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		if (line.empty())
			continue;

		std::string column;
		bool quoted = false;
		for (size_t i = 0; i < line.size(); i++) {
			char c = line[i];
			if (quoted) {
				if (c == '"' && i + 1 < line.size() && line[i + 1] == '"') {
					column += '"';
					i++;
				}
				else if (c == '"')
					quoted = false;
				else
					column += c;
			}
			else if (c == '"')
				quoted = true;
			else if (c == ',') {
				columns.push_back(column);
				column.clear();
			}
			else
				column += c;
		}
		columns.push_back(column);
	}
	return columns;
}
