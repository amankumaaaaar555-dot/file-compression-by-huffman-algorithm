#include "file_handler.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <queue>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

constexpr std::size_t kBufferSize = 1024 * 1024;
constexpr std::uint64_t kMaxFileSize = 300ULL * 1024 * 1024;
constexpr std::uint8_t kCurrentVersion = 1;

struct Node {
    unsigned char symbol = 0;
    std::uint64_t frequency = 0;
    int minSymbol = 0;
    std::uint64_t order = 0;
    Node* left = nullptr;
    Node* right = nullptr;

    bool isLeaf() const {
        return left == nullptr && right == nullptr;
    }
};

struct CompareNode {
    bool operator()(const Node* a, const Node* b) const {
        if (a->frequency != b->frequency)
            return a->frequency > b->frequency;
        if (a->minSymbol != b->minSymbol)
            return a->minSymbol > b->minSymbol;
        return a->order > b->order;
    }
};

struct HuffmanTree {
    std::vector<std::unique_ptr<Node>> nodes;
    Node* root = nullptr;
};

HuffmanTree buildTree(const std::array<std::uint64_t, 256>& frequencies) {
    HuffmanTree tree;
    std::priority_queue<Node*, std::vector<Node*>, CompareNode> heap;
    std::uint64_t order = 0;

    for (int symbol = 0; symbol < 256; ++symbol) {
        if (frequencies[symbol] == 0)
            continue;

        auto node = std::make_unique<Node>();
        node->symbol = static_cast<unsigned char>(symbol);
        node->frequency = frequencies[symbol];
        node->minSymbol = symbol;
        node->order = order++;
        heap.push(node.get());
        tree.nodes.push_back(std::move(node));
    }

    while (heap.size() > 1) {
        Node* left = heap.top();
        heap.pop();
        Node* right = heap.top();
        heap.pop();

        if (left->frequency >
            std::numeric_limits<std::uint64_t>::max() - right->frequency) {
            throw std::runtime_error("Frequency overflow.");
        }

        auto parent = std::make_unique<Node>();
        parent->frequency = left->frequency + right->frequency;
        parent->minSymbol = std::min(left->minSymbol, right->minSymbol);
        parent->order = order++;
        parent->left = left;
        parent->right = right;
        heap.push(parent.get());
        tree.nodes.push_back(std::move(parent));
    }

    if (!heap.empty())
        tree.root = heap.top();

    return tree;
}

void generateCodes(
    const Node* node,
    const std::string& prefix,
    std::array<std::string, 256>& codes
) {
    if (node == nullptr)
        return;

    if (node->isLeaf()) {
        codes[node->symbol] = prefix.empty() ? "0" : prefix;
        return;
    }

    generateCodes(node->left, prefix + "0", codes);
    generateCodes(node->right, prefix + "1", codes);
}

std::array<std::uint32_t, 256> makeCrcTable() {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < table.size(); ++i) {
        std::uint32_t value = i;
        for (int bit = 0; bit < 8; ++bit)
            value = (value & 1) ? (value >> 1) ^ 0xEDB88320U : value >> 1;
        table[i] = value;
    }
    return table;
}

std::uint32_t updateCrc(
    std::uint32_t crc,
    const unsigned char* data,
    std::size_t size
) {
    static const std::array<std::uint32_t, 256> table = makeCrcTable();
    for (std::size_t i = 0; i < size; ++i)
        crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
    return crc;
}

class BitWriter {
public:
    explicit BitWriter(std::ofstream& output) : output_(output) {}

    void writeBit(unsigned bit) {
        buffer_ = static_cast<unsigned char>((buffer_ << 1) | (bit & 1));
        if (++bitCount_ == 8) {
            output_.put(static_cast<char>(buffer_));
            buffer_ = 0;
            bitCount_ = 0;
            if (!output_)
                throw std::runtime_error("Error writing compressed data.");
        }
    }

    void finish() {
        if (bitCount_ != 0) {
            buffer_ = static_cast<unsigned char>(buffer_ << (8 - bitCount_));
            output_.put(static_cast<char>(buffer_));
        }
        if (!output_)
            throw std::runtime_error("Error writing compressed data.");
    }

private:
    std::ofstream& output_;
    unsigned char buffer_ = 0;
    unsigned bitCount_ = 0;
};

class BitReader {
public:
    explicit BitReader(std::ifstream& input) : input_(input) {}

    bool readBit(unsigned& bit) {
        if (remaining_ == 0) {
            char byte = 0;
            if (!input_.get(byte))
                return false;
            buffer_ = static_cast<unsigned char>(byte);
            remaining_ = 8;
        }
        bit = (buffer_ >> 7) & 1;
        buffer_ = static_cast<unsigned char>(buffer_ << 1);
        --remaining_;
        ++bitsRead_;
        return true;
    }

    std::uint64_t bitsRead() const {
        return bitsRead_;
    }

    void verifyPadding(std::uint64_t encodedBits) {
        if (bitsRead_ != encodedBits)
            throw std::runtime_error("Compressed data has an invalid bit length.");

        const unsigned paddingBits = static_cast<unsigned>(encodedBits % 8 == 0
            ? 0
            : 8 - encodedBits % 8);
        for (unsigned i = 0; i < paddingBits; ++i) {
            unsigned bit = 0;
            if (!readBit(bit) || bit != 0)
                throw std::runtime_error("Compressed data has invalid padding.");
        }

        char extra = 0;
        if (input_.get(extra))
            throw std::runtime_error("Compressed file contains trailing data.");
        if (input_.bad())
            throw std::runtime_error("Error reading compressed data.");
    }

private:
    std::ifstream& input_;
    unsigned char buffer_ = 0;
    unsigned remaining_ = 0;
    std::uint64_t bitsRead_ = 0;
};

void writeUInt16(std::ofstream& output, std::uint16_t value) {
    output.put(static_cast<char>(value & 0xFF));
    output.put(static_cast<char>((value >> 8) & 0xFF));
    if (!output)
        throw std::runtime_error("Failed to write compressed file header.");
}

std::uint16_t readUInt16(std::ifstream& input) {
    unsigned char bytes[2]{};
    for (unsigned char& byte : bytes) {
        char ch = 0;
        if (!input.get(ch))
            throw std::runtime_error("Incomplete compressed file header.");
        byte = static_cast<unsigned char>(ch);
    }
    return static_cast<std::uint16_t>(bytes[0] | (bytes[1] << 8));
}

void writeUInt32(std::ofstream& output, std::uint32_t value) {
    for (unsigned i = 0; i < 4; ++i)
        output.put(static_cast<char>((value >> (8 * i)) & 0xFF));
    if (!output)
        throw std::runtime_error("Failed to write compressed file header.");
}

std::uint32_t readUInt32(std::ifstream& input) {
    std::uint32_t value = 0;
    for (unsigned i = 0; i < 4; ++i) {
        char ch = 0;
        if (!input.get(ch))
            throw std::runtime_error("Incomplete checksum metadata.");
        value |= static_cast<std::uint32_t>(
            static_cast<unsigned char>(ch)) << (8 * i);
    }
    return value;
}

void writeUInt64(std::ofstream& output, std::uint64_t value) {
    for (unsigned i = 0; i < 8; ++i) {
        output.put(static_cast<char>(value & 0xFF));
        value >>= 8;
    }
    if (!output)
        throw std::runtime_error("Failed to write compressed file header.");
}

std::uint64_t readUInt64(std::ifstream& input) {
    std::uint64_t value = 0;
    for (unsigned i = 0; i < 8; ++i) {
        char ch = 0;
        if (!input.get(ch))
            throw std::runtime_error("Incomplete compressed file header.");
        value |= static_cast<std::uint64_t>(
            static_cast<unsigned char>(ch)) << (8 * i);
    }
    return value;
}

void writeVarUInt64(std::ofstream& output, std::uint64_t value) {
    while (value >= 0x80) {
        output.put(static_cast<char>((value & 0x7F) | 0x80));
        value >>= 7;
    }
    output.put(static_cast<char>(value));
    if (!output)
        throw std::runtime_error("Failed to write frequency metadata.");
}

std::uint64_t readVarUInt64(std::ifstream& input) {
    std::uint64_t value = 0;
    for (unsigned i = 0; i < 10; ++i) {
        char ch = 0;
        if (!input.get(ch))
            throw std::runtime_error("Incomplete frequency metadata.");

        const unsigned char byte = static_cast<unsigned char>(ch);
        if (i == 9 && (byte & 0xFE))
            throw std::runtime_error("Invalid frequency metadata.");
        value |= static_cast<std::uint64_t>(byte & 0x7F) << (7 * i);
        if ((byte & 0x80) == 0)
            return value;
    }
    throw std::runtime_error("Invalid frequency metadata.");
}

std::uint64_t getFileSize(std::ifstream& input) {
    const std::streampos current = input.tellg();
    input.clear();
    input.seekg(0, std::ios::end);
    const std::streampos end = input.tellg();
    if (end < 0)
        throw std::runtime_error("Cannot determine file size.");
    input.seekg(current);
    if (!input)
        throw std::runtime_error("Cannot restore file position.");
    return static_cast<std::uint64_t>(end);
}

std::string baseName(const std::string& path) {
    const std::size_t separator = path.find_last_of("/\\");
    return separator == std::string::npos ? path : path.substr(separator + 1);
}

std::string makeTemporaryPath(const std::string& outputPath) {
    const auto ticks = std::chrono::high_resolution_clock::now()
        .time_since_epoch().count();
    return outputPath + ".tmp." + std::to_string(ticks);
}

void ensureDistinctPaths(
    const std::string& inputPath,
    const std::string& outputPath
) {
    if (inputPath == outputPath)
        throw std::runtime_error("Input and output paths must differ.");

    std::ifstream existing(outputPath, std::ios::binary);
    if (existing.good())
        throw std::runtime_error("Output file already exists.");
}

std::uint64_t calculateEncodedBits(
    const std::array<std::uint64_t, 256>& frequencies,
    const std::array<std::string, 256>& codes,
    bool singleSymbol
) {
    if (singleSymbol)
        return 0;

    std::uint64_t bits = 0;
    for (std::size_t symbol = 0; symbol < frequencies.size(); ++symbol) {
        const std::uint64_t count = frequencies[symbol];
        const std::uint64_t length = codes[symbol].size();
        if (count != 0 && length >
            (std::numeric_limits<std::uint64_t>::max() - bits) / count) {
            throw std::runtime_error("Encoded data size overflow.");
        }
        bits += count * length;
    }
    return bits;
}

} // namespace

bool FileHandler::compressFile(
    const std::string& inputPath,
    const std::string& outputPath,
    const std::string& requestedFilename
) {
    std::string temporaryPath;
    try {
        ensureDistinctPaths(inputPath, outputPath);
        std::ifstream input(inputPath, std::ios::binary);
        if (!input)
            throw std::runtime_error("Cannot open input file.");

        std::array<std::uint64_t, 256> frequencies{};
        std::vector<unsigned char> buffer(kBufferSize);
        std::uint64_t originalSize = 0;
        std::uint32_t crc = 0xFFFFFFFFU;

        while (input) {
            input.read(reinterpret_cast<char*>(buffer.data()),
                       static_cast<std::streamsize>(buffer.size()));
            const std::streamsize count = input.gcount();
            if (count < 0)
                throw std::runtime_error("Error reading input file.");
            for (std::streamsize i = 0; i < count; ++i) {
                const unsigned char byte = buffer[static_cast<std::size_t>(i)];
                if (originalSize >= kMaxFileSize ||
                    frequencies[byte] == std::numeric_limits<std::uint64_t>::max()) {
                    throw std::runtime_error("Input file exceeds the 300 MB limit.");
                }
                ++frequencies[byte];
                ++originalSize;
            }
            crc = updateCrc(crc, buffer.data(), static_cast<std::size_t>(count));
        }
        if (input.bad())
            throw std::runtime_error("Error reading input file.");
        crc ^= 0xFFFFFFFFU;

        input.clear();
        input.seekg(0, std::ios::beg);
        if (!input)
            throw std::runtime_error("Cannot rewind input file.");

        HuffmanTree tree = buildTree(frequencies);
        const bool singleSymbol = tree.root != nullptr && tree.root->isLeaf();
        std::array<std::string, 256> codes{};
        generateCodes(tree.root, "", codes);

        std::uint16_t symbolCount = 0;
        for (std::uint64_t frequency : frequencies) {
            if (frequency != 0)
                ++symbolCount;
        }

        std::string filename = baseName(
            requestedFilename.empty() ? inputPath : requestedFilename);
        if (filename.size() > std::numeric_limits<std::uint16_t>::max())
            throw std::runtime_error("Original filename is too long to store.");

        temporaryPath = makeTemporaryPath(outputPath);
        std::ofstream output(temporaryPath, std::ios::binary | std::ios::trunc);
        if (!output)
            throw std::runtime_error("Cannot create compressed file.");

        output.write("HUF3", 4);
        output.put(static_cast<char>(kCurrentVersion));
        writeUInt64(output, originalSize);
        writeUInt16(output, static_cast<std::uint16_t>(filename.size()));
        output.write(filename.data(), static_cast<std::streamsize>(filename.size()));
        writeUInt16(output, symbolCount);
        for (std::size_t symbol = 0; symbol < frequencies.size(); ++symbol) {
            if (frequencies[symbol] == 0)
                continue;
            output.put(static_cast<char>(symbol));
            writeVarUInt64(output, frequencies[symbol]);
        }
        writeUInt32(output, crc);

        BitWriter bitWriter(output);
        std::array<std::uint64_t, 256> secondPassFrequencies{};
        std::uint64_t secondPassSize = 0;
        std::uint32_t secondPassCrc = 0xFFFFFFFFU;

        while (input) {
            input.read(reinterpret_cast<char*>(buffer.data()),
                       static_cast<std::streamsize>(buffer.size()));
            const std::streamsize count = input.gcount();
            if (count < 0)
                throw std::runtime_error("Error reading input file.");

            for (std::streamsize i = 0; i < count; ++i) {
                const unsigned char byte = buffer[static_cast<std::size_t>(i)];
                if (secondPassSize >= kMaxFileSize)
                    throw std::runtime_error("Input file exceeds the 300 MB limit.");
                ++secondPassFrequencies[byte];
                ++secondPassSize;
                if (!singleSymbol) {
                    for (char bit : codes[byte])
                        bitWriter.writeBit(static_cast<unsigned>(bit == '1'));
                }
            }
            secondPassCrc = updateCrc(
                secondPassCrc, buffer.data(), static_cast<std::size_t>(count));
        }
        if (input.bad())
            throw std::runtime_error("Error during file encoding.");
        secondPassCrc ^= 0xFFFFFFFFU;

        if (secondPassSize != originalSize ||
            secondPassFrequencies != frequencies ||
            secondPassCrc != crc) {
            throw std::runtime_error("Input changed while it was being compressed.");
        }

        bitWriter.finish();
        output.close();
        if (!output)
            throw std::runtime_error("Error saving compressed file.");

        std::ifstream compressed(temporaryPath, std::ios::binary | std::ios::ate);
        if (!compressed || compressed.tellg() < 0)
            throw std::runtime_error("Cannot check compressed file size.");
        const std::uint64_t compressedSize =
            static_cast<std::uint64_t>(compressed.tellg());
        compressed.close();

        if (std::rename(temporaryPath.c_str(), outputPath.c_str()) != 0)
            throw std::runtime_error("Could not finalize compressed file.");
        temporaryPath.clear();

        if (compressedSize < originalSize) {
            std::cout << "\nFile compressed successfully!\n";
        } else {
            std::cout << "\nHuffman archive created, but it is not smaller. "
                         "No compression was achieved.\n";
        }
        std::cout
                  << "Original size: " << originalSize << " bytes\n"
                  << "Compressed size: " << compressedSize << " bytes\n"
                  << "Space saved: "
                  << (originalSize == 0 ? 0.0 :
                      100.0 * static_cast<double>(originalSize - compressedSize) /
                      static_cast<double>(originalSize))
                  << "%\nCompressed file: " << outputPath << '\n';
        return true;
    } catch (const std::exception& error) {
        if (!temporaryPath.empty())
            std::remove(temporaryPath.c_str());
        std::cerr << "\nCompression error: " << error.what() << '\n';
        return false;
    }
}

bool FileHandler::decompressFile(
    const std::string& inputPath,
    const std::string& outputPath
) {
    std::string temporaryPath;
    try {
        ensureDistinctPaths(inputPath, outputPath);
        std::ifstream input(inputPath, std::ios::binary);
        if (!input)
            throw std::runtime_error("Cannot open compressed file.");

        char magicBytes[4]{};
        if (!input.read(magicBytes, sizeof(magicBytes)))
            throw std::runtime_error("Incomplete compressed file header.");
        const std::string magic(magicBytes, sizeof(magicBytes));
        if (magic != "HUF1" && magic != "HUF2" && magic != "HUF3")
            throw std::runtime_error("Invalid Huffman file format.");

        if (magic == "HUF3") {
            char version = 0;
            if (!input.get(version))
                throw std::runtime_error("Incomplete compressed file header.");
            if (static_cast<unsigned char>(version) != kCurrentVersion)
                throw std::runtime_error("Unsupported Huffman file version.");
        }

        const std::uint64_t originalSize = readUInt64(input);
        if (originalSize > kMaxFileSize)
            throw std::runtime_error("Restored file exceeds the 300 MB limit.");
        std::string originalFilename;
        if (magic == "HUF3") {
            const std::uint16_t filenameLength = readUInt16(input);
            originalFilename.resize(filenameLength);
            if (filenameLength != 0 &&
                !input.read(&originalFilename[0], filenameLength)) {
                throw std::runtime_error("Incomplete filename metadata.");
            }
        }

        std::array<std::uint64_t, 256> frequencies{};
        std::uint64_t totalFrequency = 0;
        std::uint16_t symbolCount = 0;

        if (magic == "HUF1") {
            for (std::uint64_t& frequency : frequencies) {
                frequency = readUInt64(input);
                if (frequency > std::numeric_limits<std::uint64_t>::max() -
                                totalFrequency) {
                    throw std::runtime_error("Invalid frequency table.");
                }
                totalFrequency += frequency;
                if (frequency != 0)
                    ++symbolCount;
            }
        } else {
            symbolCount = readUInt16(input);
            if (symbolCount > 256)
                throw std::runtime_error("Invalid symbol count.");

            std::array<bool, 256> seen{};
            for (std::uint16_t i = 0; i < symbolCount; ++i) {
                char symbolChar = 0;
                if (!input.get(symbolChar))
                    throw std::runtime_error("Incomplete symbol metadata.");
                const unsigned char symbol = static_cast<unsigned char>(symbolChar);
                if (seen[symbol])
                    throw std::runtime_error("Duplicate symbol in frequency table.");
                seen[symbol] = true;
                const std::uint64_t frequency = readVarUInt64(input);
                if (frequency == 0 ||
                    frequency > std::numeric_limits<std::uint64_t>::max() -
                                totalFrequency) {
                    throw std::runtime_error("Invalid frequency table.");
                }
                frequencies[symbol] = frequency;
                totalFrequency += frequency;
            }
        }

        if (totalFrequency != originalSize)
            throw std::runtime_error("Corrupted frequency metadata.");

        const bool hasChecksum = magic == "HUF3";
        const std::uint32_t expectedCrc = hasChecksum ? readUInt32(input) : 0;
        const std::streampos payloadStart = input.tellg();
        if (payloadStart < 0)
            throw std::runtime_error("Invalid compressed file header.");
        const std::uint64_t compressedSize = getFileSize(input);
        const std::uint64_t payloadStartOffset =
            static_cast<std::uint64_t>(payloadStart);

        HuffmanTree tree = buildTree(frequencies);
        if ((originalSize == 0) != (tree.root == nullptr))
            throw std::runtime_error("Invalid compressed file.");
        std::array<std::string, 256> codes{};
        generateCodes(tree.root, "", codes);

        const bool singleSymbol = tree.root != nullptr && tree.root->isLeaf();
        const std::uint64_t encodedBits =
            calculateEncodedBits(frequencies, codes, singleSymbol);
        const std::uint64_t payloadBytes =
            encodedBits / 8 + (encodedBits % 8 == 0 ? 0 : 1);
        if (payloadStartOffset > compressedSize ||
            compressedSize - payloadStartOffset != payloadBytes) {
            throw std::runtime_error("Compressed data is truncated or has trailing bytes.");
        }

        temporaryPath = makeTemporaryPath(outputPath);
        std::ofstream output(temporaryPath, std::ios::binary | std::ios::trunc);
        if (!output)
            throw std::runtime_error("Cannot create restored file.");

        std::array<std::uint64_t, 256> decodedFrequencies{};
        std::uint32_t actualCrc = 0xFFFFFFFFU;

        if (originalSize != 0) {
            if (singleSymbol) {
                std::vector<unsigned char> repeated(kBufferSize);
                std::fill(repeated.begin(), repeated.end(), tree.root->symbol);
                std::uint64_t remaining = originalSize;
                while (remaining != 0) {
                    const std::size_t count = static_cast<std::size_t>(
                        std::min<std::uint64_t>(remaining, repeated.size()));
                    output.write(reinterpret_cast<const char*>(repeated.data()),
                                 static_cast<std::streamsize>(count));
                    if (!output)
                        throw std::runtime_error("Error writing restored file.");
                    actualCrc = updateCrc(actualCrc, repeated.data(), count);
                    remaining -= count;
                }
                decodedFrequencies[tree.root->symbol] = originalSize;
            } else {
                BitReader bitReader(input);
                std::vector<unsigned char> decoded(kBufferSize);
                std::size_t decodedCount = 0;
                std::uint64_t produced = 0;
                const Node* current = tree.root;

                while (produced < originalSize) {
                    unsigned bit = 0;
                    if (!bitReader.readBit(bit))
                        throw std::runtime_error("Compressed data is incomplete.");
                    current = bit == 0 ? current->left : current->right;
                    if (current == nullptr)
                        throw std::runtime_error("Invalid Huffman bit sequence.");

                    if (!current->isLeaf())
                        continue;

                    const unsigned char symbol = current->symbol;
                    decoded[decodedCount++] = symbol;
                    ++decodedFrequencies[symbol];
                    ++produced;
                    current = tree.root;

                    if (decodedCount == decoded.size()) {
                        output.write(reinterpret_cast<const char*>(decoded.data()),
                                     static_cast<std::streamsize>(decodedCount));
                        if (!output)
                            throw std::runtime_error("Error writing restored file.");
                        actualCrc = updateCrc(actualCrc, decoded.data(), decodedCount);
                        decodedCount = 0;
                    }
                }

                if (current != tree.root)
                    throw std::runtime_error("Compressed data ends inside a Huffman code.");
                if (decodedCount != 0) {
                    output.write(reinterpret_cast<const char*>(decoded.data()),
                                 static_cast<std::streamsize>(decodedCount));
                    if (!output)
                        throw std::runtime_error("Error writing restored file.");
                    actualCrc = updateCrc(actualCrc, decoded.data(), decodedCount);
                }
                bitReader.verifyPadding(encodedBits);
            }
        }

        if (decodedFrequencies != frequencies)
            throw std::runtime_error("Decoded data does not match the frequency table.");
        actualCrc ^= 0xFFFFFFFFU;
        if (hasChecksum && actualCrc != expectedCrc)
            throw std::runtime_error("Checksum verification failed; the file may be corrupted.");

        output.close();
        if (!output)
            throw std::runtime_error("Error saving restored file.");

        if (std::rename(temporaryPath.c_str(), outputPath.c_str()) != 0)
            throw std::runtime_error("Could not finalize restored file.");
        temporaryPath.clear();

        std::cout << "\nFile decompressed successfully!\n"
                  << "Restored size: " << originalSize << " bytes\n"
                  << (originalFilename.empty() ? "" :
                      "Original filename: " + originalFilename + "\n")
                  << "Output file: " << outputPath << '\n';
        return true;
    } catch (const std::exception& error) {
        if (!temporaryPath.empty())
            std::remove(temporaryPath.c_str());
        std::cerr << "\nDecompression error: " << error.what() << '\n';
        return false;
    }
}
