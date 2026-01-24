#ifndef ANALYSISENGINE_H
#define ANALYSISENGINE_H

#include <QObject>
#include <QVector>
#include <QString>
#include <QRectF>
#include "MusicData.h"

class AnalysisEngine : public QObject
{
    Q_OBJECT
public:
    // Onset Detection 算法类型
    enum class OnsetAlgorithm {
        Energy,     // 能量法 - 适合大多数乐器，对音符起音敏感
        HFC,        // 高频内容 - 适合打击乐
        Complex,    // 复杂域 - 适合复杂信号
        Phase,      // 相位域 - 适合清晰相位变化
        Default     // 默认 (通常是 HFC)
    };
    Q_ENUM(OnsetAlgorithm)

    // 调式/音阶类型
    enum class MusicalScale {
        Chromatic,      // 半音阶/通用 - 默认，不做任何音高限制
        CMajor,         // C大调 - 黑键吸附到最近白键
        GMajor,         // G大调 - 只允许白键 + F#
        Pentatonic      // 五声调式 - 只允许 1,2,3,5,6 (宫商角徵羽)
    };
    Q_ENUM(MusicalScale)

    explicit AnalysisEngine(QObject *parent = nullptr);

    struct IsolationParams {
        QString inputPath;
        QString outputPath;
        double t_start;
        double t_end;
        double f_min;
        double f_max;
    };

    void analyze(const QVector<float> &samples, int sampleRate, float pitchThreshold, float rmsThreshold, double minDuration);
    void isolateAudio(const IsolationParams &params);
    void quantize(double bpm);
    void deleteNote(int index);
    const QVector<MusicNote>& getResults() const { return m_results; }

    // 设置 Onset 检测算法
    void setOnsetAlgorithm(OnsetAlgorithm algo) { m_onsetAlgorithm = algo; }
    OnsetAlgorithm onsetAlgorithm() const { return m_onsetAlgorithm; }

    // 设置调式/音阶
    void setMusicalScale(MusicalScale scale) { m_musicalScale = scale; }
    MusicalScale musicalScale() const { return m_musicalScale; }


signals:
    void progressChanged(int percent);
    void analysisFinished();
    void audioIsolated(const QString &outputPath);
    void pythonError(const QString &msg);

private:
    QVector<MusicNote> m_results;
    OnsetAlgorithm m_onsetAlgorithm = OnsetAlgorithm::Default;  // 默认使用 Specflux（频谱通量，适合分离音符）
    MusicalScale m_musicalScale = MusicalScale::Chromatic;  // 默认半音阶（不做限制）

    // Aubio-based analysis (only implementation)
    void analyzeWithAubio(const QVector<float> &samples, int sampleRate,
                         float pitchThreshold, float rmsThreshold, double minDuration);

    // Internal helpers
    double freqToMidi(double freq);
    double midiToFreq(double midi);
    double quantizePitch(double freq);  // 吸附到最近的半音（应用调式）
    QString midiToNoteName(int midi);
    int quantizeToScale(int midi, MusicalScale scale);  // 调式吸附：黑键→白键
};

#endif // ANALYSISENGINE_H
