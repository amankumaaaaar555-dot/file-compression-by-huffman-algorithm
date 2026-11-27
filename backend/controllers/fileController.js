
"use strict";

const path = require("path");
const fs = require("fs");
const crypto = require("crypto");
const { spawn } = require("child_process");

// ==========================================
// PROJECT DIRECTORIES
// ==========================================

const backendDir = path.resolve(__dirname, "..");
const projectDir = path.resolve(backendDir, "..");

const executablePath = path.join(projectDir, "huffman.exe");

const uploadsDir = path.join(backendDir, "uploads");
const outputsDir = path.join(backendDir, "outputs");

const PROCESS_TIMEOUT_MS = 15 * 60 * 1000;

fs.mkdirSync(uploadsDir, { recursive: true });
fs.mkdirSync(outputsDir, { recursive: true });


// ==========================================
// RUN C++ HUFFMAN PROGRAM
// ==========================================

function runHuffman(operation, inputPath, outputPath, originalFilename) {
    return new Promise((resolve, reject) => {

        if (!fs.existsSync(executablePath)) {
            return reject(
                new Error("huffman.exe not found. Compile the C++ project first.")
            );
        }

        if (!fs.existsSync(inputPath)) {
            return reject(
                new Error("Input file not found: " + inputPath)
            );
        }

        let child;
        let stdout = "";
        let stderr = "";
        let settled = false;

        const finish = (error, output) => {
            if (settled) return;
            settled = true;
            clearTimeout(timeout);

            if (error) {
                reject(error);
            } else {
                resolve(output);
            }
        };

        try {
            const args = operation === "compress"
                ? ["compress", inputPath, outputPath, originalFilename]
                : ["decompress", inputPath, outputPath];

            child = spawn(executablePath, args, {
                cwd: projectDir,
                windowsHide: true,
                stdio: ["ignore", "pipe", "pipe"]
            });
        } catch (error) {
            return reject(error);
        }

        // Timeout prevents an indefinitely pending request.
        const timeout = setTimeout(() => {
            child.kill();

            finish(
                new Error(
                    "Huffman compression timed out after 15 minutes. " +
                    "Check the C++ program and try a smaller file."
                )
            );
        }, PROCESS_TIMEOUT_MS);

        child.stdout.on("data", (data) => {
            stdout += data.toString();
        });

        child.stderr.on("data", (data) => {
            stderr += data.toString();
        });

        child.on("error", (error) => {
            finish(
                new Error("Could not start the C++ program: " + error.message)
            );
        });

        child.on("close", (code) => {
            if (code !== 0) {
                const error = new Error(
                    stderr.trim() || stdout.trim() ||
                    "C++ process exited with code " + code
                );
                error.code = "HUFFMAN_OPERATION_FAILED";
                return finish(error);
            }

            finish(null, stdout);
        });
    });
}


// ==========================================
// FILE SIZE HELPER
// ==========================================

function getFileSize(filePath) {
    return fs.statSync(filePath).size;
}


// ==========================================
// CLEANUP TEMPORARY FILES
// ==========================================

async function cleanupFiles(...filePaths) {
    const validPaths = filePaths.filter(Boolean);

    await Promise.all(
        validPaths.map(async (filePath) => {
            try {
                await fs.promises.rm(filePath, { force: true });
            } catch (error) {
                console.error("Cleanup error:", error.message);
            }
        })
    );
}


// ==========================================
// VALIDATE UPLOAD
// ==========================================

function validateUpload(req, res) {
    if (!req.file) {
        res.status(400).json({
            message: "Please upload a file."
        });

        return false;
    }

    return true;
}

function safeFilename(filename) {
    const name = path.basename(path.win32.basename(filename))
        .replace(/[\u0000-\u001f\u007f]/g, "")
        .trim();
    return name && name !== "." && name !== ".." ? name : "download";
}

function readStoredOriginalFilename(filePath) {
    const fd = fs.openSync(filePath, "r");
    try {
        const fixedHeader = Buffer.alloc(15);
        if (fs.readSync(fd, fixedHeader, 0, fixedHeader.length, 0) !== fixedHeader.length ||
            fixedHeader.toString("ascii", 0, 4) !== "HUF3" ||
            fixedHeader[4] !== 1) {
            return null;
        }

        const filenameLength = fixedHeader.readUInt16LE(13);
        const filename = Buffer.alloc(filenameLength);
        if (filenameLength !== 0 &&
            fs.readSync(fd, filename, 0, filenameLength, fixedHeader.length) !== filenameLength) {
            return null;
        }
        return safeFilename(filename.toString("utf8"));
    } finally {
        fs.closeSync(fd);
    }
}


// ==========================================
// SEND DOWNLOAD
// ==========================================

function sendDownload(res, outputPath, downloadName) {
    return new Promise((resolve, reject) => {
        res.download(outputPath, downloadName, (error) => {
            if (error) {
                reject(error);
            } else {
                resolve();
            }
        });
    });
}


// ==========================================
// SET STATISTICS HEADERS
// ==========================================

function setStatisticsHeaders(
    res,
    operation,
    originalSize,
    compressedSize,
    executionTime
) {
    res.setHeader("X-Operation", operation);
    res.setHeader("X-Original-Size", String(originalSize));
    res.setHeader("X-Compressed-Size", String(compressedSize));
    res.setHeader("X-Execution-Time", executionTime.toFixed(2));
}


// ==========================================
// COMPRESS FILE
// ==========================================

async function compressFile(req, res) {

    if (!validateUpload(req, res)) return;

    const inputPath = path.resolve(req.file.path);

    const sourceFilename = safeFilename(req.file.originalname);
    const originalName = path.parse(sourceFilename).name;

    // Unique path prevents collisions between uploads with same names.
    const uniqueId = crypto.randomUUID();

    const outputPath = path.join(
        outputsDir,
        `${uniqueId}.huff`
    );

    const downloadName = `${originalName}.huff`;

    const startTime = process.hrtime.bigint();

    try {
        console.log("------------------------------------");
        console.log("Starting compression");
        console.log("Input:", req.file.originalname);
        console.log("Size:", getFileSize(inputPath), "bytes");
        console.log("------------------------------------");

        const output = await runHuffman(
            "compress",
            inputPath,
            outputPath,
            sourceFilename
        );

        if (!fs.existsSync(outputPath)) {
            throw new Error(
                "C++ did not generate a compressed file. " +
                output.trim()
            );
        }

        const originalSize = getFileSize(inputPath);
        const compressedSize = getFileSize(outputPath);

        const executionTime =
            Number(process.hrtime.bigint() - startTime) / 1e6;

        setStatisticsHeaders(
            res,
            "compression",
            originalSize,
            compressedSize,
            executionTime
        );
        res.setHeader(
            "X-Compression-Outcome",
            compressedSize < originalSize
                ? "smaller"
                : compressedSize === originalSize ? "unchanged" : "larger"
        );

        console.log("Compression completed.");
        console.log("Original size:", originalSize);
        console.log("Compressed size:", compressedSize);
        console.log("Execution time:", executionTime.toFixed(2), "ms");

        await sendDownload(res, outputPath, downloadName);

    } catch (error) {
        console.error("Compression error:", error.message);

        if (!res.headersSent && !res.destroyed) {
            const notCompressible =
                /cannot be compressed|not compressible|not smaller/i
                    .test(error.message);

            const statusCode = notCompressible
                ? 422
                : error.code === "HUFFMAN_OPERATION_FAILED" ? 400 : 500;
            res.status(statusCode).json({
                message: error.message || "Compression failed."
            });
        } else if (!res.destroyed) {
            res.destroy(error);
        }

    } finally {
        await cleanupFiles(inputPath, outputPath);
        console.log("Compression temporary files cleaned up.");
    }
}


// ==========================================
// DECOMPRESS FILE
// ==========================================

async function decompressFile(req, res) {

    if (!validateUpload(req, res)) return;

    const inputPath = path.resolve(req.file.path);

    const uniqueId = crypto.randomUUID();

    const outputPath = path.join(
        outputsDir,
        `${uniqueId}_restored`
    );

    let downloadName = `${path.parse(safeFilename(req.file.originalname)).name}_restored`;

    const startTime = process.hrtime.bigint();

    try {
        downloadName = readStoredOriginalFilename(inputPath) ||
            safeFilename(downloadName);
        console.log("------------------------------------");
        console.log("Starting decompression");
        console.log("Input:", req.file.originalname);
        console.log("Size:", getFileSize(inputPath), "bytes");
        console.log("------------------------------------");

        const output = await runHuffman(
            "decompress",
            inputPath,
            outputPath
        );

        if (!fs.existsSync(outputPath)) {
            throw new Error(
                "C++ did not generate the restored file. " +
                output.trim()
            );
        }

        const compressedSize = getFileSize(inputPath);
        const originalSize = getFileSize(outputPath);

        const executionTime =
            Number(process.hrtime.bigint() - startTime) / 1e6;

        setStatisticsHeaders(
            res,
            "decompression",
            originalSize,
            compressedSize,
            executionTime
        );

        console.log("Decompression completed.");
        console.log("Restored size:", originalSize);
        console.log("Compressed size:", compressedSize);
        console.log("Execution time:", executionTime.toFixed(2), "ms");

        await sendDownload(res, outputPath, downloadName);

    } catch (error) {
        console.error("Decompression error:", error.message);

        if (!res.headersSent && !res.destroyed) {
            res.status(error.code === "HUFFMAN_OPERATION_FAILED" ? 400 : 500).json({
                message: error.message || "Decompression failed."
            });
        } else if (!res.destroyed) {
            res.destroy(error);
        }

    } finally {
        await cleanupFiles(inputPath, outputPath);
        console.log("Decompression temporary files cleaned up.");
    }
}


// ==========================================
// EXPORT CONTROLLERS
// ==========================================

module.exports = {
    compressFile,
    decompressFile
};
