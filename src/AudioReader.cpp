#include "AudioReader.h"
#include <QDebug>
#include <QtMath>
#include <QUrl>

AudioReader::AudioReader(QObject *parent)
    : QObject(parent)
{
    m_decoder = new QAudioDecoder(this);

    connect(m_decoder, &QAudioDecoder::bufferReady, this, &AudioReader::onBufferReady);
    connect(m_decoder, &QAudioDecoder::finished, this, &AudioReader::onFinished);
    // Note: QAudioDecoder signal is 'error' in some versions, 'errorOccurred' in others.
    // Using 'error' with QOverload to disambiguate from the error() getter.
    connect(m_decoder, QOverload<QAudioDecoder::Error>::of(&QAudioDecoder::error),
            this, &AudioReader::onError);
}

AudioReader::~AudioReader()
{
}

void AudioReader::loadAudio(const QString &filePath)
{
    m_samples.clear();
    m_errorString.clear();
    
    qDebug() << "DEBUG: AudioReader::loadAudio path:" << filePath;
    
    m_isSuppressed = true; // SUPPRESS SIGNALS
    m_decoder->stop(); 
    m_isSuppressed = false; // RESTORE
    
    m_decoder->setSource(QUrl::fromLocalFile(filePath));
    m_decoder->start();
    qDebug() << "DEBUG: AudioReader::loadAudio started decoder";
}

void AudioReader::onBufferReady()
{
    QAudioBuffer buffer = m_decoder->read();
    if (buffer.isValid()) {
        if (!m_format.isValid()) {
            m_format = buffer.format();
        }
        appendBuffer(buffer);
        
        // Very rough progress estimation
        // In real app, we might check duration if available, but QAudioDecoder duration can be -1
        emit progress(0); 
    }
}

void AudioReader::onFinished()
{
    if (m_isSuppressed) return;

    if (m_decoder->error() == QAudioDecoder::NoError) {
        emit finished(true);
    }
}

void AudioReader::onError(QAudioDecoder::Error error)
{
    if (m_isSuppressed) return;
    
    m_errorString = m_decoder->errorString();
    emit finished(false);
}

void AudioReader::appendBuffer(const QAudioBuffer &buffer)
{
    const int frameCount = buffer.frameCount();
    const int channelCount = buffer.format().channelCount();
    
    // We want to convert everything to float mono
    // This is a simplified converter.
    
    // Check format
    if (buffer.format().sampleFormat() == QAudioFormat::Float) {
        const float *data = buffer.constData<float>();
        for (int i = 0; i < frameCount; ++i) {
            float sum = 0;
            for (int c = 0; c < channelCount; ++c) {
                sum += data[i * channelCount + c];
            }
            m_samples.append(sum / channelCount);
        }
    } else if (buffer.format().sampleFormat() == QAudioFormat::Int16) {
        const qint16 *data = buffer.constData<qint16>();
        for (int i = 0; i < frameCount; ++i) {
            float sum = 0;
            for (int c = 0; c < channelCount; ++c) {
                sum += data[i * channelCount + c];
            }
            // Normalize Int16 to -1.0..1.0
            m_samples.append((sum / channelCount) / 32768.0f);
        }
    } else {
        // Fallback or other formats (Int32, UInt8 etc)
        // For now, let's assume we mostly get Float or Int16 from typical decoders
        // If needed, we can add more cases.
        qWarning() << "Unsupported sample format:" << buffer.format().sampleFormat();
    }
}
