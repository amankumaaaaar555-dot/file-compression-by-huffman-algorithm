
#include "huffman.h"
#include "file_handler.h"

#include <iostream>
#include <string>

int main(int argc, char* argv[]) {

    if (argc > 1) {
        const std::string operation = argv[1];
        if (operation == "compress" && (argc == 4 || argc == 5)) {
            return FileHandler::compressFile(
                argv[2], argv[3], argc == 5 ? argv[4] : argv[2]
            ) ? 0 : 1;
        }
        if (operation == "decompress" && argc == 4) {
            return FileHandler::decompressFile(argv[2], argv[3]) ? 0 : 1;
        }
        std::cerr << "Usage: huffman.exe compress <input> <output> [original-name]\n"
                     "   or: huffman.exe decompress <input> <output>\n";
        return 2;
    }

    int choice;

    cout << "\n====================================\n";
    cout << "       HUFFMAN FILE COMPRESSION\n";
    cout << "====================================\n";

    cout << "\n1. Text Encoding Demo";
    cout << "\n2. Compress File";
    cout << "\n3. Decompress File";
    cout << "\n4. Exit";

    cout << "\n\nEnter your choice: ";
    cin >> choice;

    switch (choice) {

        case 1: {

            cin.ignore();

            HuffmanCoding huffman;
            string text;

            cout << "\nEnter text: ";
            getline(cin, text);

            if (text.empty()) {
                cout << "Input cannot be empty.\n";
                break;
            }

            auto frequency = huffman.calculateFrequency(text);

            huffman.displayFrequencies(frequency);

            huffman.buildTree(frequency);

            auto codes = huffman.generateCodes();

            huffman.displayCodes(codes);

            string encoded = huffman.encode(text, codes);

            cout << "\nEncoded Text:\n" << encoded << endl;

            break;
        }

        case 2: {

            string inputPath, outputPath;

            cout << "\nEnter input file path: ";
            cin >> ws;
            getline(cin, inputPath);

            cout << "Enter output compressed file path: ";
            getline(cin, outputPath);

            return FileHandler::compressFile(inputPath, outputPath) ? 0 : 1;

        }

        case 3: {

            string inputPath, outputPath;

            cout << "\nEnter compressed file path: ";
            cin >> ws;
            getline(cin, inputPath);

            cout << "Enter restored output file path: ";
            getline(cin, outputPath);

            return FileHandler::decompressFile(inputPath, outputPath) ? 0 : 1;

        }

        case 4:

            cout << "\nThank you for using Huffman Compression!\n";
            break;

        default:

            cout << "\nInvalid choice!\n";
    }

    return 0;
}
