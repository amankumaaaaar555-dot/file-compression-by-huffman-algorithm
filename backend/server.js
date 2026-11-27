
const express = require("express");
const cors = require("cors");
const path = require("path");
const fileRoutes = require("./routes/fileRoutes");

const app = express();
const PORT = 5000;
const frontendDir = path.resolve(__dirname, "..", "frontend");

app.use(cors({
    origin: true,
    exposedHeaders: [
        "X-Operation",
        "X-Original-Size",
        "X-Compressed-Size",
        "X-Compression-Ratio",
        "X-Space-Saved",
        "X-Execution-Time",
        "X-Compression-Outcome",
        "Content-Disposition"
    ]
}));

app.use(express.json());

app.use("/api/files", fileRoutes);
app.use(express.static(frontendDir));

app.listen(PORT, () => {
    console.log(`Server running at http://localhost:${PORT}`);
});
