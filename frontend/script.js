
"use strict";

// ==========================================
// HuffmanZip - File Compression Dashboard
// ==========================================

const API_BASE_URL = "http://localhost:5000/api/files";
const STORAGE_KEY = "huffmanZipDashboardResults";
const MAX_UPLOAD_BYTES = 300 * 1024 * 1024;

// DOM Elements
const fileInput = document.getElementById("fileInput");
const dropZone = document.querySelector(".drop-zone");

const compressBtn = document.getElementById("compressBtn");
const decompressBtn = document.getElementById("decompressBtn");
const processBtn = document.getElementById("processBtn");

const fileDetails = document.getElementById("fileDetails");
const statusMessage = document.getElementById("statusMessage");
const result = document.getElementById("result");

const originalSizeElement = document.getElementById("originalSize");
const compressedSizeElement = document.getElementById("compressedSize");
const compressionRatioElement = document.getElementById("compressionRatio");
const spaceSavedElement = document.getElementById("spaceSaved");
const executionTimeElement = document.getElementById("executionTime");

// Application State
let selectedFile = null;
let currentOperation = "compress";
let isProcessing = false;

// ==========================================
// Utility Functions
// ==========================================

function formatBytes(bytes) {
    bytes = Number(bytes);

    if (!Number.isFinite(bytes) || bytes < 0) {
        return "N/A";
    }

    if (bytes === 0) {
        return "0 Bytes";
    }

    const units = ["Bytes", "KB", "MB", "GB", "TB"];
    const index = Math.min(
        Math.floor(Math.log(bytes) / Math.log(1024)),
        units.length - 1
    );

    return `${(bytes / Math.pow(1024, index)).toFixed(2)} ${units[index]}`;
}

function showStatus(message, type = "info") {
    statusMessage.textContent = message;
    statusMessage.className = `status-message ${type}`;
    saveDashboardState();
}

function showResult(message, type = "info") {
    result.textContent = message;
    result.className = `result-placeholder ${type}`;
    saveDashboardState();
}

function getHeaderNumber(headers, headerName) {
    const value = headers.get(headerName);

    if (value === null || value.trim() === "") {
        return null;
    }

    const number = Number(value);
    return Number.isFinite(number) ? number : null;
}

// ==========================================
// SAVE AND RESTORE DASHBOARD RESULTS
// ==========================================

function saveDashboardState() {
    try {
        const state = {
            originalSize: originalSizeElement.textContent,
            compressedSize: compressedSizeElement.textContent,
            compressionRatio: compressionRatioElement.textContent,
            spaceSaved: spaceSavedElement.textContent,
            executionTime: executionTimeElement.textContent,
            spaceSavedColor: spaceSavedElement.style.color,

            statusText: statusMessage.textContent,
            statusClass: statusMessage.className,

            resultText: result.textContent,
            resultClass: result.className
        };

        sessionStorage.setItem(STORAGE_KEY, JSON.stringify(state));
    } catch (error) {
        console.warn("Could not save dashboard results:", error);
    }
}

function restoreDashboardState() {
    try {
        const savedData = sessionStorage.getItem(STORAGE_KEY);

        if (!savedData) {
            originalSizeElement.textContent = "—";
            compressedSizeElement.textContent = "—";
            compressionRatioElement.textContent = "—";
            spaceSavedElement.textContent = "—";
            executionTimeElement.textContent = "—";

            showStatus("Ready", "success");
            showResult("Select a file to get started.", "info");
            return;
        }

        const state = JSON.parse(savedData);

        originalSizeElement.textContent = state.originalSize || "—";
        compressedSizeElement.textContent = state.compressedSize || "—";
        compressionRatioElement.textContent = state.compressionRatio || "—";
        spaceSavedElement.textContent = state.spaceSaved || "—";
        executionTimeElement.textContent = state.executionTime || "—";

        spaceSavedElement.style.color = state.spaceSavedColor || "";

        statusMessage.textContent = state.statusText || "Ready";
        statusMessage.className = state.statusClass || "status-message success";

        result.textContent = state.resultText || "Select a file to get started.";
        result.className = state.resultClass || "result-placeholder info";

    } catch (error) {
        console.error("Could not restore dashboard results:", error);
    }
}

function resetStatistics() {
    originalSizeElement.textContent = "—";
    compressedSizeElement.textContent = "—";
    compressionRatioElement.textContent = "—";
    spaceSavedElement.textContent = "—";
    executionTimeElement.textContent = "—";

    spaceSavedElement.style.color = "";

    saveDashboardState();
}

// ==========================================
// FILE SELECTION
// ==========================================

function handleFileSelection(file) {
    if (!file || isProcessing) {
        return;
    }

    if (file.size > MAX_UPLOAD_BYTES) {
        selectedFile = null;
        fileInput.value = "";
        fileDetails.textContent = "No file selected";
        processBtn.disabled = true;
        showStatus("The maximum file size is 300 MB.", "error");
        showResult("Choose a smaller file to continue.", "error");
        return;
    }

    selectedFile = file;

    fileDetails.textContent =
        `${file.name} | ${formatBytes(file.size)} | ${file.type || "Unknown file type"}`;

    resetStatistics();

    showStatus("File selected successfully.", "success");
    showResult("Ready to process your file.", "info");

    processBtn.disabled = false;
    updateProcessButton();
}

fileInput.addEventListener("change", function () {
    handleFileSelection(fileInput.files[0]);
});

// ==========================================
// DRAG AND DROP
// ==========================================

dropZone.addEventListener("dragover", function (event) {
    event.preventDefault();
    dropZone.classList.add("dragover");
});

dropZone.addEventListener("dragleave", function () {
    dropZone.classList.remove("dragover");
});

dropZone.addEventListener("drop", function (event) {
    event.preventDefault();
    dropZone.classList.remove("dragover");

    if (isProcessing) {
        return;
    }

    const file = event.dataTransfer.files[0];

    if (file) {
        handleFileSelection(file);

        if (selectedFile !== file) {
            return;
        }

        try {
            const transfer = new DataTransfer();
            transfer.items.add(file);
            fileInput.files = transfer.files;
        } catch (error) {
            console.warn("Could not update file input:", error);
        }
    }
});

// ==========================================
// OPERATION SELECTION
// ==========================================

function updateProcessButton() {
    processBtn.textContent =
        currentOperation === "compress"
            ? "Compress File →"
            : "Decompress File →";
}

function selectOperation(operation) {
    if (isProcessing) {
        return;
    }

    currentOperation = operation;

    compressBtn.classList.toggle("active", operation === "compress");
    decompressBtn.classList.toggle("active", operation === "decompress");

    updateProcessButton();

    showStatus(
        operation === "compress"
            ? "Compression mode selected."
            : "Decompression mode selected.",
        "info"
    );

    processBtn.disabled = !selectedFile;
}

compressBtn.addEventListener("click", function () {
    selectOperation("compress");
});

decompressBtn.addEventListener("click", function () {
    selectOperation("decompress");
});

// ==========================================
// DOWNLOAD FILE
// ==========================================

function downloadFile(blob, filename) {
    const url = URL.createObjectURL(blob);
    const link = document.createElement("a");

    link.href = url;
    link.download = filename;
    link.style.display = "none";

    document.body.appendChild(link);
    link.click();
    link.remove();

    // Keep the download URL alive longer for browser compatibility.
    // This does not clear or modify dashboard statistics.
    setTimeout(function () {
        URL.revokeObjectURL(url);
    }, 60000);
}

// ==========================================
// DOWNLOAD FILENAME
// ==========================================

function getDownloadFilename(headers, originalName, operation) {
    const disposition = headers.get("Content-Disposition");

    if (disposition) {
        const match = disposition.match(
            /filename\*?=(?:UTF-8'')?["']?([^"';\n]+)["']?/i
        );

        if (match) {
            try {
                return decodeURIComponent(match[1]);
            } catch (error) {
                return match[1];
            }
        }
    }

    if (operation === "compress") {
        const baseName = originalName.replace(/\.[^/.]+$/, "");
        return `${baseName}.huff`;
    }

    const baseName = originalName.replace(/\.huff$/i, "");
    return `${baseName}_restored`;
}

// ==========================================
// UPDATE STATISTICS
// ==========================================

function updateStatistics(originalSize, compressedSize, executionTime) {
    originalSize = Number(originalSize);
    compressedSize = Number(compressedSize);
    executionTime = Number(executionTime);

    if (
        !Number.isFinite(originalSize) ||
        !Number.isFinite(compressedSize) ||
        originalSize < 0 ||
        compressedSize < 0
    ) {
        console.error("Invalid file size values:", {
            originalSize,
            compressedSize
        });

        showStatus("Could not calculate file statistics.", "error");
        return;
    }

    originalSizeElement.textContent = formatBytes(originalSize);
    compressedSizeElement.textContent = formatBytes(compressedSize);

    const ratio = compressedSize > 0
        ? originalSize / compressedSize
        : 0;

    compressionRatioElement.textContent = `${ratio.toFixed(2)}:1`;

    if (originalSize > 0) {
        const savedPercentage =
            ((originalSize - compressedSize) / originalSize) * 100;

        if (savedPercentage >= 0) {
            spaceSavedElement.textContent =
                `${savedPercentage.toFixed(2)}%`;

            spaceSavedElement.style.color = "#10b981";
        } else {
            spaceSavedElement.textContent =
                `Size increased by ${Math.abs(savedPercentage).toFixed(2)}%`;

            spaceSavedElement.style.color = "#ef4444";
        }
    } else {
        spaceSavedElement.textContent = "N/A";
    }

    executionTimeElement.textContent =
        Number.isFinite(executionTime) && executionTime >= 0
            ? `${executionTime.toFixed(2)} ms`
            : "N/A";

    // Save statistics immediately after updating them.
    saveDashboardState();

    console.log("Dashboard statistics updated:", {
        originalSize,
        compressedSize,
        executionTime
    });
}

// ==========================================
// MAIN FILE PROCESSING
// ==========================================

async function processFile() {
    if (isProcessing) {
        return;
    }

    if (!selectedFile) {
        showStatus("Please select a file first.", "error");
        return;
    }

    const operation = currentOperation;
    const fileBeingProcessed = selectedFile;

    const endpoint = operation === "compress"
        ? `${API_BASE_URL}/compress`
        : `${API_BASE_URL}/decompress`;

    const formData = new FormData();
    formData.append("file", fileBeingProcessed);

    isProcessing = true;

    processBtn.disabled = true;
    compressBtn.disabled = true;
    decompressBtn.disabled = true;
    processBtn.textContent = "Processing...";

    showStatus(
        operation === "compress"
            ? "Compressing your file..."
            : "Decompressing your file...",
        "info"
    );

    showResult("Please wait while your file is processed.", "info");

    const startTime = performance.now();

    try {
        const response = await fetch(endpoint, {
            method: "POST",
            body: formData
        });

        if (!response.ok) {
            let errorMessage = "File processing failed.";

            try {
                const errorData = await response.json();
                errorMessage = errorData.message || errorMessage;
            } catch (error) {
                // Use the default error message.
            }

            throw new Error(errorMessage);
        }

        const blob = await response.blob();
        const endTime = performance.now();

        if (!blob || blob.size === 0) {
            throw new Error("The server returned an empty output file.");
        }

        // Read backend statistics, if available.
        const headerOriginalSize = getHeaderNumber(
            response.headers,
            "X-Original-Size"
        );

        const headerCompressedSize = getHeaderNumber(
            response.headers,
            "X-Compressed-Size"
        );

        const headerExecutionTime = getHeaderNumber(
            response.headers,
            "X-Execution-Time"
        );

        // Use actual file sizes if custom headers are unavailable.
        const originalSize = headerOriginalSize !== null
            ? headerOriginalSize
            : (
                operation === "compress"
                    ? fileBeingProcessed.size
                    : blob.size
            );

        const compressedSize = headerCompressedSize !== null
            ? headerCompressedSize
            : (
                operation === "compress"
                    ? blob.size
                    : fileBeingProcessed.size
            );

        const executionTime = headerExecutionTime !== null
            ? headerExecutionTime
            : endTime - startTime;

        // Update and save dashboard statistics.
        updateStatistics(
            originalSize,
            compressedSize,
            executionTime
        );

        const filename = getDownloadFilename(
            response.headers,
            fileBeingProcessed.name,
            operation
        );

        // Start downloading the processed file.
        downloadFile(blob, filename);

        const compressionOutcome = response.headers.get("X-Compression-Outcome");
        const archiveIsNotSmaller = operation === "compress" && (
            compressionOutcome === "larger" ||
            compressionOutcome === "unchanged" ||
            compressedSize >= originalSize
        );

        if (archiveIsNotSmaller) {
            showStatus(
                "Archive created, but Huffman coding did not reduce the file size.",
                "warning"
            );
            showResult(
                `${filename} was downloaded, but it is not smaller than the original. ` +
                "Already-compressed, encrypted, or high-entropy files often cannot be reduced.",
                "warning"
            );
        } else if (operation === "compress") {
            showStatus("File compressed successfully!", "success");
            showResult(
                `${filename} is ready. Your download has started.`,
                "success"
            );
        } else {
            showStatus("File decompressed successfully!", "success");
            showResult(
                `${filename} is ready. Your download has started.`,
                "success"
            );
        }

        // Save final successful state.
        saveDashboardState();

    } catch (error) {
        console.error("Processing error:", error);

        showStatus(
            error.message || "File processing failed.",
            "error"
        );

        showResult(
            "An error occurred while processing your file.",
            "error"
        );

    } finally {
        isProcessing = false;

        compressBtn.disabled = false;
        decompressBtn.disabled = false;

        processBtn.disabled = !selectedFile;
        updateProcessButton();
    }
}

// ==========================================
// PROCESS BUTTON
// ==========================================

processBtn.addEventListener("click", processFile);

// Prevent accidental form submission/page refresh.
document.addEventListener("submit", function (event) {
    event.preventDefault();
}, true);

// ==========================================
// INITIAL DASHBOARD SETUP
// ==========================================

// Do not reset successful results when the page loads.
// Restore the previous session's statistics instead.
restoreDashboardState();

updateProcessButton();

processBtn.disabled = true;

console.log("HuffmanZip JavaScript loaded successfully.");
