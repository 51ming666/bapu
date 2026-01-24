#ifndef WAVUTILS_H
#define WAVUTILS_H

#include <QString>
#include <QObject>

class WavUtils
{
public:
    /**
     * @brief Slices a WAV file from start time to end time.
     * @param inputPath Path to source WAV file.
     * @param outputPath Path to destination WAV file.
     * @param t_start Start time in seconds.
     * @param t_end End time in seconds.
     * @return true if successful, false otherwise.
     */
    static bool sliceWav(const QString &inputPath, const QString &outputPath, double t_start, double t_end);

private:
    struct WavHeader {
        char riff[4];           // "RIFF"
        quint32 overallSize;    // File Size - 8
        char wave[4];           // "WAVE"
        char fmt[4];            // "fmt "
        quint32 fmtChunkSize;   // 16 for PCM
        quint16 formatType;     // 1 for PCM
        quint16 channels;
        quint32 sampleRate;
        quint32 byteRate;
        quint16 blockAlign;
        quint16 bitsPerSample;
        char data[4];           // "data"
        quint32 dataSize;       // Data Size
    };
};

#endif // WAVUTILS_H
