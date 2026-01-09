#include "AnalysisEngine.h"
#include <QtMath>
#include <QDebug>
#include <QProcess>
#include <QFileInfo>
#include <QDir>
#include <QCoreApplication>
#include <QCoreApplication>
#include <QRegularExpression>
#include <QtConcurrent/QtConcurrent>
#include <QFuture>
#include <QFutureWatcher>

#ifdef ENABLE_AUBIO
// #include <aubio/aubio.h.h>
#endif

// Standard YIN algorithm implementation
// Reference: "YIN, a fundamental frequency estimator for speech and music" (Cheveigné and Kawahara, 2002)

AnalysisEngine::AnalysisEngine(QObject *parent)
    : QObject(parent)
{
}

void AnalysisEngine::analyze(const QVector<float> &samples, int sampleRate, float pitchThreshold, float rmsThreshold, double minDuration)
{
    m_results.clear();
    
    int hopSize = 512; // Increased from 128 for speed (Window/4 is standard)
    int windowSize = 2048;

    qDebug() << "DEBUG: Analyze Start. Samples:" << samples.size();
    if (samples.isEmpty() || sampleRate <= 0) {
        emit analysisFinished();
        return;
    }

    qDebug() << "Starting Analysis. PitchThresh:" << pitchThreshold << " RMS:" << rmsThreshold << " Dur:" << minDuration;

    // Run in background to avoid freezing UI
    (void)QtConcurrent::run([this, samples, sampleRate, pitchThreshold, rmsThreshold, minDuration, hopSize, windowSize]() {
        QVector<MusicNote> localResults;
        bool inNote = false;
        MusicNote currentNote;
        
        int totalSteps = (samples.size() - windowSize) / hopSize;
        int currentStep = 0;
        int lastProgress = -1;

        for (int i = 0; i < samples.size() - windowSize; i += hopSize) {
             // Progress Reporting
             currentStep++;
             int p = (currentStep * 100) / totalSteps;
             if (p != lastProgress) {
                 lastProgress = p;
                 QMetaObject::invokeMethod(this, [this, p](){ emit progressChanged(p); });
             }

             QVector<float> window = samples.mid(i, windowSize);
             
             // 0. RMS Energy Check
             double sumSq = 0;
             for (float s : window) sumSq += s * s;
             double rms = qSqrt(sumSq / window.size());
             
             if (rms < rmsThreshold) { // User RMS Threshold
                 if (inNote) {
                     // Note ended by silence
                     if (currentNote.duration > 0.05) localResults.append(currentNote);
                     inNote = false;
                 }
                 continue; // Skip processing pitch for silence
             }

             double pitch = getPitchYin(window, sampleRate, pitchThreshold);

             if (pitch > 0) {
                 if (!inNote) {
                     // Start new note
                     inNote = true;
                     currentNote.startTime = (double)i / sampleRate;
                     currentNote.frequency = pitch;
                     currentNote.noteName = midiToNoteName((int)qRound(freqToMidi(pitch)));
                     currentNote.duration = (double)hopSize / sampleRate;
                 } else {
                     // Check pitch continuity (e.g., within 1 semitone)
                     double semitoneDiff = 12.0 * qLn(pitch / currentNote.frequency) / qLn(2.0);
                     if (qAbs(semitoneDiff) < 1.0) {
                        // Same note, extend duration
                        currentNote.duration = ((double)(i + hopSize) / sampleRate) - currentNote.startTime;
                        // Optional: Average frequency for better accuracy
                        // currentNote.frequency = (currentNote.frequency * 0.9) + (pitch * 0.1); 
                     } else {
                        // Pitch changed significantly -> New note
                        if (currentNote.duration > 0.05) localResults.append(currentNote);
                        
                        // Start new
                        currentNote.startTime = (double)i / sampleRate;
                        currentNote.frequency = pitch;
                        currentNote.noteName = midiToNoteName((int)qRound(freqToMidi(pitch)));
                        currentNote.duration = (double)hopSize / sampleRate;
                     }
                 }
             } else {
                 if (inNote) {
                     // Note ended (silence)
                     if (currentNote.duration > 0.05) localResults.append(currentNote);
                     inNote = false;
                 }
             }
        }
        
        // Close last note
        // Close last note
        
        // Close last note
        if (inNote && currentNote.duration > 0.05) {
             localResults.append(currentNote);
        }

        // Post-processing 1: Merge Adjacent Notes (Fix Fragmentation)
        QVector<MusicNote> mergedResults;
        if (!localResults.isEmpty()) {
            mergedResults.append(localResults.first());
            for (int i = 1; i < localResults.size(); ++i) {
                MusicNote &prev = mergedResults.last();
                const MusicNote &curr = localResults[i];
                
                // Calc gap and pitch diff
                double gap = curr.startTime - (prev.startTime + prev.duration);
                double pitchDiff = 12.0 * qLn(curr.frequency / prev.frequency) / qLn(2.0);
                
                // If gap is small (< 50ms) AND pitch is similar (< 1 semitone)
                if (gap < 0.05 && qAbs(pitchDiff) < 1.0) {
                    // Merge: Extend previous note to cover current
                    prev.duration = (curr.startTime + curr.duration) - prev.startTime;
                } else {
                    mergedResults.append(curr);
                }
            }
        } else {
            mergedResults = localResults;
        }

        // Post-processing 2: Filter short notes
        QVector<MusicNote> filteredResults;
        for (const auto &n : mergedResults) {
            if (n.duration >= minDuration) { // User Min Duration
                filteredResults.append(n);
            }
        }

        // Thread-safe update
        QMetaObject::invokeMethod(this, [this, filteredResults]() {
            m_results = filteredResults;
            emit analysisFinished();
        });
    });
}

void AnalysisEngine::quantize(double bpm)
{
    if (m_results.isEmpty() || bpm <= 0) return;
    
    // 16th note grid
    double beatDuration = 60.0 / bpm;
    double gridStep = beatDuration / 4.0;
    
    for (auto &note : m_results) {
        // Quantize Start Time
        double quantizedStart = qRound(note.startTime / gridStep) * gridStep;
        note.startTime = quantizedStart;
        
        // Quantize Duration
        double quantizedDur = qRound(note.duration / gridStep) * gridStep;
        if (quantizedDur < gridStep) quantizedDur = gridStep; // Min duration
        note.duration = quantizedDur;
    }
    
    emit analysisFinished();
}

double AnalysisEngine::getPitchYin(const QVector<float> &buffer, int sampleRate, float threshold)
{
    int W = buffer.size() / 2; // Search range
    QVector<double> yinBuffer(W, 0.0);
    
    // 1. Difference Function
    for (int tau = 0; tau < W; ++tau) {
        for (int i = 0; i < W; ++i) {
            double delta = buffer[i] - buffer[i + tau];
            yinBuffer[tau] += delta * delta;
        }
    }
    
    // 2. Cumulative Mean Normalized Difference
    yinBuffer[0] = 1.0;
    double runningSum = 0.0;
    for (int tau = 1; tau < W; ++tau) {
        runningSum += yinBuffer[tau];
        if (runningSum == 0) yinBuffer[tau] = 1.0; 
        else yinBuffer[tau] *= tau / runningSum;
    }
    
    // 3. Absolute Threshold
    int bestTau = -1;
    for (int tau = 1; tau < W; ++tau) {
        if (yinBuffer[tau] < threshold) {
            bestTau = tau;
            while (tau + 1 < W && yinBuffer[tau + 1] < yinBuffer[tau]) {
                bestTau = tau + 1;
                tau++;
            }
            break;
        }
    }
    
    // If no match found under threshold, find global minimum
    if (bestTau == -1) {
        int minTau = 0;
        double minVal = 1000.0;
        for (int tau = 2; tau < W; ++tau) {
            if (yinBuffer[tau] < minVal) {
                minVal = yinBuffer[tau];
                minTau = tau;
            }
        }
        // Only accept if minimum is reasonable
        if (minVal < 0.4) {
             bestTau = minTau;
        } else {
            return 0; // No pitch
        }
    }
    
    // Step 4: Parabolic Interpolation
    double betterTau = bestTau;
    if (bestTau > 0 && bestTau < W - 1) {
        double s0 = yinBuffer[bestTau - 1];
        double s1 = yinBuffer[bestTau];
        double s2 = yinBuffer[bestTau + 1];
        double adjustment = (s2 - s0) / (2.0 * (2.0 * s1 - s2 - s0));
        betterTau += adjustment;
    }
    

    
    if (betterTau <= 0) return 0; // Prevent div by zero or negative
    
    return (double)sampleRate / betterTau;
}

double AnalysisEngine::freqToMidi(double freq)
{
    if (freq <= 0) return 0;
    return 69 + 12 * qLn(freq / 440.0) / qLn(2.0);
}

QString AnalysisEngine::midiToNoteName(int midi)
{
    const QString noteNames[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    int octave = (midi / 12) - 1;
    int noteIndex = midi % 12;
    if (noteIndex < 0) {
        noteIndex += 12;
        octave--;
    }
    return noteNames[noteIndex] + QString::number(octave);
}



void AnalysisEngine::isolateAudio(const IsolationParams &params)
{
    QString scriptPath = QCoreApplication::applicationDirPath() + "/../scripts/isolate_audio.py";
#ifdef QT_DEBUG
    scriptPath = QCoreApplication::applicationDirPath() + "/../../scripts/isolate_audio.py";
#endif

    QStringList args;
    args << scriptPath 
         << params.inputPath 
         << params.outputPath
         << "--t_start" << QString::number(params.t_start)
         << "--t_end" << QString::number(params.t_end)
         << "--f_min" << QString::number(params.f_min)
         << "--f_max" << QString::number(params.f_max);

    qDebug() << "Running Python Isolation:" << args;

    QProcess *process = new QProcess(this);
    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            [this, process, params](int exitCode, QProcess::ExitStatus exitStatus) {
        
        if (exitStatus == QProcess::NormalExit && exitCode == 0) {
            QString out = QString::fromUtf8(process->readAllStandardOutput());
            if (out.contains("SUCCESS")) {
                emit audioIsolated(params.outputPath);
            } else {
                emit pythonError("Isolation failed: " + out);
            }
        } else {
            QString err = QString::fromUtf8(process->readAllStandardError());
            emit pythonError("Process failed: " + err);
        }

        process->deleteLater();
    });
    
    QString pythonPath = "C:/Users/Admin/AppData/Local/Python/pythoncore-3.14-64/python.exe";
    if (!QFileInfo::exists(pythonPath)) {
        pythonPath = "python";
    }
    process->start(pythonPath, args);
}

void AnalysisEngine::deleteNote(int index)
{
    if (index >= 0 && index < m_results.size()) {
        m_results.removeAt(index);
    }
}

