#include "WavUtils.h"
#include <QFile>
#include <QDataStream>
#include <QDebug>

bool WavUtils::sliceWav(const QString &inputPath, const QString &outputPath, double t_start, double t_end)
{
    QFile inFile(inputPath);
    if (!inFile.open(QIODevice::ReadOnly)) {
        qCritical() << "WavUtils: Failed to open input file" << inputPath;
        return false;
    }

    // Read Header
    WavHeader header;
    QDataStream in(&inFile);
    in.setByteOrder(QDataStream::LittleEndian);

    // Read chunks manually to handle potential variable header sizes (basic parsing)
    // For simplicity/speed in this context, we assume standard canonical WAV header (44 bytes)
    // Ideally we would parse the chunks.
    
    if (inFile.read((char*)&header, sizeof(WavHeader)) != sizeof(WavHeader)) {
        qCritical() << "WavUtils: Invalid WAV header size";
        return false;
    }

    // Validate Signature
    if (strncmp(header.riff, "RIFF", 4) != 0 || strncmp(header.wave, "WAVE", 4) != 0) {
        qCritical() << "WavUtils: Invalid WAV signature";
        return false;
    }

    // Calculate Offsets
    quint32 bytesPerSample = header.bitsPerSample / 8;
    quint32 bytesPerFrame = header.channels * bytesPerSample;
    quint32 byteRate = header.sampleRate * bytesPerFrame; // Should match header.byteRate

    qint64 startByte = t_start * byteRate;
    qint64 endByte = t_end * byteRate;
    qint64 dataLength = endByte - startByte;

    // Align to frame
    startByte = (startByte / bytesPerFrame) * bytesPerFrame;
    dataLength = (dataLength / bytesPerFrame) * bytesPerFrame;

    // Standard header offset is 44 bytes.
    // NOTE: This assumes 'data' chunk immediately follows 'fmt' chunk. 
    // Real-world files might have 'LIST' chunks etc. 
    // We should seek to 'data' start properly.
    
    // Reset to start and find 'data'
    inFile.seek(12); // Skip RIFF + WAVE
    
    bool foundData = false;
    quint32 chunkLen = 0;
    char chunkId[4];

    while (!inFile.atEnd()) {
        if (inFile.read(chunkId, 4) != 4) break;
        in >> chunkLen;

        if (strncmp(chunkId, "data", 4) == 0) {
            foundData = true;
            header.dataSize = chunkLen; // Original data size
            break;
        } else if (strncmp(chunkId, "fmt ", 4) == 0) {
            // Already read fmt in struct, just skip
            inFile.seek(inFile.pos() + chunkLen);
        } else {
            // Skip unknown chunks
            inFile.seek(inFile.pos() + chunkLen);
        }
    }

    if (!foundData) {
        qCritical() << "WavUtils: 'data' chunk not found";
        return false;
    }

    qint64 dataOffset = inFile.pos(); // Position of actual PCM data

    // Check bounds
    if (startByte >= header.dataSize) {
        qWarning() << "WavUtils: Start time beyond valid data";
        return false; // Or generate empty
    }
    if (startByte + dataLength > header.dataSize) {
        dataLength = header.dataSize - startByte;
    }
    if (dataLength < 0) dataLength = 0;

    // Prepare Output Header
    WavHeader outHeader = header;
    outHeader.dataSize = (quint32)dataLength;
    outHeader.overallSize = 36 + outHeader.dataSize;
    memcpy(outHeader.data, "data", 4); // Ensure signature

    // Write Output
    QFile outFile(outputPath);
    if (!outFile.open(QIODevice::WriteOnly)) {
        qCritical() << "WavUtils: Failed to create output file" << outputPath;
        return false;
    }

    if (outFile.write((const char*)&outHeader, sizeof(WavHeader)) != sizeof(WavHeader)) {
         return false;
    }

    // Seek Input and specific read
    if (!inFile.seek(dataOffset + startByte)) {
         qCritical() << "WavUtils: Failed to seek input";
         return false;
    }

    // Stream Copy (Chunked)
    const qint64 BUFFER_SIZE = 4096;
    char buffer[BUFFER_SIZE];
    qint64 remaining = dataLength;

    while (remaining > 0) {
        qint64 toRead = qMin(remaining, BUFFER_SIZE);
        qint64 read = inFile.read(buffer, toRead);
        if (read <= 0) break;
        outFile.write(buffer, read);
        remaining -= read;
    }

    inFile.close();
    outFile.close();
    
    qDebug() << "WavUtils: Sliced" << (dataLength / byteRate) << "seconds to" << outputPath;
    return true;
}
