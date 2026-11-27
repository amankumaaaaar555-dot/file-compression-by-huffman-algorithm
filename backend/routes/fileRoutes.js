
const express = require("express");
const multer = require("multer");
const path = require("path");

const {
    compressFile,
    decompressFile
} = require("../controllers/fileController");

const router = express.Router();

const uploadsDir = path.resolve(__dirname, "..", "uploads");

const upload = multer({
    dest: uploadsDir,
    limits: {
        fileSize: 300 * 1024 * 1024,
        files: 1
    }
});

function uploadSingleFile(req, res, next) {
    upload.single("file")(req, res, (error) => {
        if (!error) {
            next();
            return;
        }

        const tooLarge = error instanceof multer.MulterError &&
            error.code === "LIMIT_FILE_SIZE";
        res.status(tooLarge ? 413 : 400).json({
            message: tooLarge
                ? "The maximum upload size is 300 MB."
                : error.message || "Could not receive the uploaded file."
        });
    });
}

router.post("/compress", uploadSingleFile, compressFile);

router.post("/decompress", uploadSingleFile, decompressFile);

module.exports = router;
