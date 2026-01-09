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

    // Python Integration


signals:
    void progressChanged(int percent);
    void analysisFinished();
    void audioIsolated(const QString &outputPath);
    void pythonError(const QString &msg);

private:
    QVector<MusicNote> m_results;
    
    // Internal algorithms
    double freqToMidi(double freq);
    QString midiToNoteName(int midi);
    
    // YIN Implementation
    double getPitchYin(const QVector<float> &buffer, int sampleRate, float threshold = 0.15f);
};

#endif // ANALYSISENGINE_H
