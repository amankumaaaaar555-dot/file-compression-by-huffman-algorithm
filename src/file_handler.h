
#ifndef FILE_HANDLER_H
#define FILE_HANDLER_H

#include <string>

using namespace std;

class FileHandler {
public:
    static bool compressFile(
        const string& inputPath,
        const string& outputPath,
        const string& originalFilename = ""
    );
    static bool decompressFile(const string& inputPath, const string& outputPath);
};

#endif
