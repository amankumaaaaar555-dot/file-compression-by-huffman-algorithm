
#include "huffman.h"

// Constructor
HuffmanCoding::HuffmanCoding() {
    root = nullptr;
}

// Destructor
HuffmanCoding::~HuffmanCoding() {
    deleteTree(root);
}

// Free memory occupied by Huffman Tree
void HuffmanCoding::deleteTree(HuffmanNode* node) {

    if (node == nullptr) {
        return;
    }

    deleteTree(node->left);
    deleteTree(node->right);

    delete node;
}

// Step 1: Calculate character frequencies
unordered_map<char, int>
HuffmanCoding::calculateFrequency(const string& text) {

    unordered_map<char, int> frequency;

    for (char ch : text) {
        frequency[ch]++;
    }

    return frequency;
}

// Step 2: Display character frequencies
void HuffmanCoding::displayFrequencies(
    const unordered_map<char, int>& frequency
) {

    cout << "\nCharacter Frequencies\n";
    cout << "---------------------\n";

    for (const auto& entry : frequency) {

        if (entry.first == ' ') {
            cout << "[SPACE]";
        }
        else {
            cout << entry.first;
        }

        cout << " : " << entry.second << endl;
    }
}

// Step 3: Construct Huffman Tree using Min Heap
void HuffmanCoding::buildTree(
    const unordered_map<char, int>& frequency
) {

    // Delete previously constructed tree
    deleteTree(root);
    root = nullptr;

    priority_queue<
        HuffmanNode*,
        vector<HuffmanNode*>,
        Compare
    > minHeap;

    // Create leaf nodes
    for (const auto& entry : frequency) {

        minHeap.push(
            new HuffmanNode(entry.first, entry.second)
        );
    }

    // Handle empty input
    if (minHeap.empty()) {
        return;
    }

    // Greedy algorithm
    while (minHeap.size() > 1) {

        // Extract minimum frequency node
        HuffmanNode* left = minHeap.top();
        minHeap.pop();

        // Extract second minimum frequency node
        HuffmanNode* right = minHeap.top();
        minHeap.pop();

        // Create parent node
        HuffmanNode* parent = new HuffmanNode(
            '\0',
            left->frequency + right->frequency
        );

        parent->left = left;
        parent->right = right;

        // Insert combined node back into Min Heap
        minHeap.push(parent);
    }

    // Final remaining node becomes root
    root = minHeap.top();
}

// Step 4: Generate Huffman Codes recursively
void HuffmanCoding::generateCodes(
    HuffmanNode* node,
    string code,
    unordered_map<char, string>& codes
) {

    if (node == nullptr) {
        return;
    }

    // Check whether current node is a leaf
    if (node->isLeaf()) {

        // Handle single-character input
        if (code.empty()) {
            code = "0";
        }

        codes[node->character] = code;
        return;
    }

    // Left branch represents 0
    generateCodes(
        node->left,
        code + "0",
        codes
    );

    // Right branch represents 1
    generateCodes(
        node->right,
        code + "1",
        codes
    );
}

// Public function for generating codes
unordered_map<char, string>
HuffmanCoding::generateCodes() {

    unordered_map<char, string> codes;

    generateCodes(root, "", codes);

    return codes;
}

// Step 5: Display Huffman Codes
void HuffmanCoding::displayCodes(
    const unordered_map<char, string>& codes
) {

    cout << "\nHuffman Codes\n";
    cout << "---------------------\n";

    for (const auto& entry : codes) {

        if (entry.first == ' ') {
            cout << "[SPACE]";
        }
        else {
            cout << entry.first;
        }

        cout << " : " << entry.second << endl;
    }
}

// Step 6: Encode original text
string HuffmanCoding::encode(
    const string& text,
    const unordered_map<char, string>& codes
) {

    string encodedText;

    for (char ch : text) {

        auto it = codes.find(ch);

        if (it == codes.end()) {
            throw runtime_error("Character code not found.");
        }

        encodedText += it->second;
    }

    return encodedText;
}
