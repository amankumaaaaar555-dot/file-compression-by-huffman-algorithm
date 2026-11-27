
# HuffmanZip – Lossless File Compression System

## 1. Project Overview

HuffmanZip is a lossless file compression application based on the Huffman Coding algorithm.

It uses frequency analysis, a greedy strategy, a priority queue, and a binary tree to generate variable-length prefix codes.

The application allows users to:
- Compress files into the `.huff` format.
- Decompress previously compressed `.huff` files.
- Download the generated files.
- View compression statistics and execution information through a web dashboard.

## 2. Objectives

- Implement Huffman Coding using C++.
- Apply greedy algorithms and priority queues.
- Support binary file compression and decompression.
- Preserve the original file contents during decompression.
- Develop a user-friendly web interface.
- Connect the C++ algorithm with a Node.js backend.

## 3. Technology Stack

| Component | Technology |
|---|---|
| Core algorithm | C++ |
| Frontend | HTML, CSS, JavaScript |
| Backend | Node.js, Express.js |
| File upload | Multer |
| API communication | Fetch API |
| Compiler | MinGW GCC |
| Development environment | Visual Studio Code |

## 4. Build and Run

From the project root, build the C++ engine with MinGW GCC:

```sh
g++ -O2 -std=c++17 src/main.cpp src/huffman.cpp src/file_handler.cpp -o huffman.exe
```

Install and start the backend from `backend/`:

```sh
npm install
npm start
```

Open `frontend/index.html` in a browser or serve the `frontend/` directory with
a local static-file server. Input and restored files are limited to 300 MiB
(300 × 1024 × 1024 bytes) per file.

## 5. Project Architecture

The application has three main layers:

### Frontend
- Accepts file uploads.
- Allows compression or decompression selection.
- Sends files to the backend.
- Displays processing results and statistics.
- Downloads the generated file.

### Backend
- Receives uploaded files through Express and Multer.
- Executes the C++ program.
- Passes input and output file paths to the executable.
- Returns the generated file and performance information.

### C++ Algorithm
- Reads the input file in binary mode.
- Calculates byte frequencies.
- Constructs a Huffman tree.
- Generates Huffman codes.
- Encodes or decodes the file.
- Stores and reads the compression metadata.

## 6. Huffman Coding Algorithm

Huffman Coding is a greedy algorithm used for lossless data compression.

### Steps

1. Read the input data.
2. Calculate the frequency of each byte.
3. Insert the frequency nodes into a min-priority queue.
4. Remove the two nodes with the smallest frequencies.
5. Create a parent node with their combined frequency.
6. Insert the parent node back into the queue.
7. Repeat until one node remains.
8. Generate binary codes by traversing the tree.
9. Encode the input using the generated codes.

During decompression, the frequency information is used to rebuild the same Huffman tree and recover the original data.

## 7. Data Structures Used

| Data Structure | Purpose |
|---|---|
| Frequency Array | Stores the frequency of each byte |
| Priority Queue | Selects the two minimum-frequency nodes |
| Binary Tree | Represents Huffman codes |
| Hash Map / Code Table | Stores generated codes |
| Bit Buffer | Packs encoded bits into bytes |

## 8. File Format

New archives use `HUF3`, a compact binary format containing:

- The `HUF3` signature and format version.
- The original size (64-bit), original filename, and CRC-32 checksum.
- A count of the symbols present, followed by each symbol and its
  variable-length 64-bit frequency.
- The Huffman bitstream, packed into bytes with zero-valued final padding.

Only symbols present in the input are stored. Empty files and files with one
unique byte value are represented explicitly. The decoder validates the
frequency table, payload length and padding, decoded frequencies, and checksum
before publishing the restored file. Existing `HUF1` and `HUF2` archives remain
supported for decompression.

## 9. Complexity Analysis

Let:
- n = number of input bytes
- k = number of distinct byte values
- B = number of encoded bits

| Operation | Time Complexity |
|---|---|
| Frequency calculation | O(n) |
| Huffman tree construction | O(k log k) |
| Code generation | O(k) |
| Encoding | O(n) |
| Decoding | O(B) |

Since the byte alphabet contains at most 256 distinct values, k ≤ 256.

The overall compression time is O(n + k log k), excluding file-system overhead.

The decoding time is O(B), where B is the number of encoded bits.

## 10. Advantages

- Lossless compression.
- Supports binary data.
- Uses a greedy algorithm.
- Efficient tree construction using a priority queue.
- Reconstructs original data using stored frequency information.
- Provides a graphical interface for file operations.

## 11. Limitations

- The header introduces storage overhead, especially for small files.
- Already compressed files may not become smaller.
- The custom `.huff` format is specific to this application.
- Compression performance depends on the frequency distribution of the input data.

## 12. Future Enhancements

- Add compression history.
- Display a Huffman tree visualization.
- Compare Huffman Coding with other compression algorithms.
- Improve output filename and extension preservation.
- Continue optimizing streaming throughput for very large files.
- Add download and processing history.

## 13. Conclusion

HuffmanZip demonstrates the practical application of greedy algorithms, binary trees, and priority queues in data compression.

The project combines a C++ implementation with a web-based interface and Node.js backend to provide an interactive lossless file compression system.
