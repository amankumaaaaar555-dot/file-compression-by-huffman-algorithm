
#ifndef HUFFMAN_H
#define HUFFMAN_H

#include <iostream>
#include <string>
#include <unordered_map>
#include <queue>
#include <vector>
#include <stdexcept>

using namespace std;

// Node structure for Huffman Tree
struct HuffmanNode {

    char character;
    int frequency;

    HuffmanNode* left;
    HuffmanNode* right;

    HuffmanNode(char ch, int freq) {
        character = ch;
        frequency = freq;
        left = nullptr;
        right = nullptr;
    }

    bool isLeaf() const {
        return left == nullptr && right == nullptr;
    }
};

// Comparator for Min Heap
struct Compare {

    bool operator()(HuffmanNode* a, HuffmanNode* b) const {
        return a->frequency > b->frequency;
    }
};

// Main Huffman Coding class
class HuffmanCoding {

private:

    HuffmanNode* root;

    void generateCodes(
        HuffmanNode* node,
        string code,
        unordered_map<char, string>& codes
    );

    void deleteTree(HuffmanNode* node);

public:

    HuffmanCoding();

    ~HuffmanCoding();

    unordered_map<char, int> calculateFrequency(
        const string& text
    );

    void buildTree(
        const unordered_map<char, int>& frequency
    );

    unordered_map<char, string> generateCodes();

    string encode(
        const string& text,
        const unordered_map<char, string>& codes
    );

    void displayFrequencies(
        const unordered_map<char, int>& frequency
    );

    void displayCodes(
        const unordered_map<char, string>& codes
    );
};

#endif
