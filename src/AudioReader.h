#ifndef AUDIOREADER_H
#define AUDIOREADER_H

#include <QObject>
#include <QAudioDecoder>
#include <QVector>
#include <QAudioBuffer>
#include <QAudioFormat>

class AudioReader : public QObject
{
    Q_OBJECT
public:
    explicit AudioReader(QObject *parent = nullptr);
    ~AudioReader();

    void loadAudio(const QString &filePath);
    const QVector<float>& getSamples() const { return m_samples; }
    int getSampleRate() const { return m_format.sampleRate(); }
    QString getErrorString() const { return m_errorString; }

signals:
    void progress(int percent);
    void finished(bool success);

private slots:
    void onBufferReady();
    void onFinished();
    void onError(QAudioDecoder::Error error);

private:
    QAudioDecoder *m_decoder;
    QVector<float> m_samples;
    QAudioFormat m_format;
    QString m_errorString;
    
    // Internal helper to convert buffer
    void appendBuffer(const QAudioBuffer &buffer);
    
    bool m_isSuppressed = false;
};

#endif // AUDIOREADER_H
