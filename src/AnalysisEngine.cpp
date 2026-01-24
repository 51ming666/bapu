#include "AnalysisEngine.h"
#include "WavUtils.h"
#include "MusicalScale.h"
#include <QtMath>
#include <QDebug>
#include <QProcess>
#include <QFileInfo>
#include <QDir>
#include <QCoreApplication>
#include <QRegularExpression>
#include <QtConcurrent/QtConcurrent>
#include <algorithm>  // for std::sort

// ═══════════════════════════════════════════════════════════════
//  Aubio - Professional Audio DSP Library
// ═══════════════════════════════════════════════════════════════
#include <aubio/aubio.h>

AnalysisEngine::AnalysisEngine(QObject *parent)
    : QObject(parent)
{
}

void AnalysisEngine::analyze(const QVector<float> &samples, int sampleRate, float pitchThreshold, float rmsThreshold, double minDuration)
{
    m_results.clear();

    qDebug() << "DEBUG: Analyze Start. Samples:" << samples.size();
    if (samples.isEmpty() || sampleRate <= 0) {
        emit analysisFinished();
        return;
    }

    qDebug() << "Using Aubio DSP for analysis (ONSET + PITCH detection)";
    analyzeWithAubio(samples, sampleRate, pitchThreshold, rmsThreshold, minDuration);
}

// ═══════════════════════════════════════════════════════════════
//  Aubio-based Analysis (Professional DSP Library)
// ═══════════════════════════════════════════════════════════════
void AnalysisEngine::analyzeWithAubio(const QVector<float> &samples, int sampleRate,
                                       float pitchThreshold, float rmsThreshold, double minDuration)
{
    // Run analysis in background thread - Aubio objects created inside thread
    (void)QtConcurrent::run([this, samples, sampleRate, pitchThreshold, rmsThreshold, minDuration]() {
        // ═══════════════════════════════════════════════════════════════
        //  优化后的 Aubio 参数 - 根据用户建议调整
        // ═══════════════════════════════════════════════════════════════
        // bufferSize 需要足够大以检测最低频率 (C2 = 65Hz)
        // 44100 Hz 下，建议 4096 以获得更好的低频精度
        const uint_t bufferSize = 4096;     // 增大窗口（黄金法则：2048 或 4096）
        const uint_t hopSize = 1024;        // bufferSize 的 1/4
        const uint_t sampleRateNative = static_cast<uint_t>(sampleRate);

        qDebug() << "Aubio Config: bufferSize=" << bufferSize << "hopSize=" << hopSize
                 << "threshold=" << pitchThreshold << "rms=" << rmsThreshold;

        // ─────────────────────────────────────────────────────────────
        //  Create Aubio Objects (owned by this thread)
        // ─────────────────────────────────────────────────────────────
        fvec_t *aubioInput = new_fvec(hopSize);
        fvec_t *aubioOutputOnset = new_fvec(1);
        fvec_t *aubioOutputPitch = new_fvec(1);

        // ═══════════════════════════════════════════════════════════════
        //  Onset 检测算法选择
        // ═══════════════════════════════════════════════════════════════
        // specflux (频谱通量) - 检测音色/频谱变化，适合分离混响中的音符
        // complex (复数域) - 同样检测音色变化
        // energy (能量法) - 只看音量，不适合混响环境
        const char* onsetMethod = "specflux";  // 默认使用 specflux
        switch (m_onsetAlgorithm) {
            case OnsetAlgorithm::Energy:  onsetMethod = "energy";  break;
            case OnsetAlgorithm::HFC:     onsetMethod = "hfc";     break;
            case OnsetAlgorithm::Complex: onsetMethod = "complex"; break;
            case OnsetAlgorithm::Phase:   onsetMethod = "phase";   break;
            case OnsetAlgorithm::Default: onsetMethod = "specflux";  break;
        }
        qDebug() << "Using Onset Algorithm:" << onsetMethod << "(spectral flux - better for reverb/separation)";

        aubio_onset_t *onset = new_aubio_onset(onsetMethod, bufferSize, hopSize, sampleRateNative);

        // 使用标准 YIN 算法 - 对频率计算最精确
        aubio_pitch_t *pitch = new_aubio_pitch("yin", bufferSize, hopSize, sampleRateNative);

        qDebug() << "Using pitch algorithm: yin (standard - most accurate)";

        // RAII cleanup helpers
        auto cleanup = [&]() {
            if (aubioInput) del_fvec(aubioInput);
            if (aubioOutputOnset) del_fvec(aubioOutputOnset);
            if (aubioOutputPitch) del_fvec(aubioOutputPitch);
            if (onset) del_aubio_onset(onset);
            if (pitch) del_aubio_pitch(pitch);
        };

        // Validate creation
        if (!aubioInput || !aubioOutputOnset || !aubioOutputPitch || !onset || !pitch) {
            qCritical() << "Failed to create Aubio objects - Aubio library not properly linked!";
            cleanup();
            QMetaObject::invokeMethod(this, [this]() {
                emit analysisFinished();
            });
            return;
        }

        // ─────────────────────────────────────────────────────────────
        //  Configure Aubio Parameters (使用用户传入的参数)
        // ─────────────────────────────────────────────────────────────
        // Onset Detection - specflux 更敏感，需要更高的阈值避免误检
        // 0.15 对 energy 合适，但对 specflux 太低（会把一个音符切成多段）
        float effectiveOnsetThreshold = pitchThreshold;
        if (m_onsetAlgorithm == OnsetAlgorithm::Default || strcmp(onsetMethod, "specflux") == 0) {
            effectiveOnsetThreshold = qMax(pitchThreshold, 0.35f);  // specflux 最小 0.35
            qDebug() << "Using elevated onset threshold for specflux:" << effectiveOnsetThreshold;
        }
        aubio_onset_set_threshold(onset, effectiveOnsetThreshold);

        // Pitch Detection - 设置静音阈值和单位
        aubio_pitch_set_unit(pitch, "Hz");
        aubio_pitch_set_silence(pitch, -45.0);  // 设置静音阈值为 -45dB

        qDebug() << "Aubio silence threshold set to -45dB";

        QVector<MusicNote> localResults;
        QVector<float> onsetTimes;

        const float* sampleData = samples.constData();
        const uint_t totalSamples = static_cast<uint_t>(samples.size());

        // ═══════════════════════════════════════════════════════════════
        //  预处理：检测音频开头的实际起始位置（跳过静音）
        // ═══════════════════════════════════════════════════════════════
        uint_t silenceStart = 0;
        const float silenceThreshold = 0.01f;  // 静音检测阈值
        const uint_t minSilenceSamples = sampleRate / 10;  // 至少 0.1 秒

        // 从前 3 秒检测第一个非静音位置
        uint_t searchEnd = qMin(static_cast<uint_t>(sampleRate * 3.0), totalSamples);
        for (uint_t i = 0; i < searchEnd; i += hopSize) {
            double sumSq = 0;
            uint_t checkSamples = qMin(hopSize, totalSamples - i);
            for (uint_t j = 0; j < checkSamples; ++j) {
                sumSq += sampleData[i + j] * sampleData[i + j];
            }
            double rms = qSqrt(sumSq / checkSamples);

            if (rms > silenceThreshold) {
                // 找到可能的开始，再验证后面是否持续有声音
                bool sustained = true;
                for (uint_t k = i; k < qMin(i + sampleRate, totalSamples); k += hopSize) {
                    double windowSum = 0;
                    uint_t winSamples = qMin(hopSize, totalSamples - k);
                    for (uint_t j = 0; j < winSamples; ++j) {
                        windowSum += sampleData[k + j] * sampleData[k + j];
                    }
                    if (qSqrt(windowSum / winSamples) < silenceThreshold * 0.5f) {
                        sustained = false;
                        break;
                    }
                }
                if (sustained) {
                    silenceStart = i;
                    break;
                }
            }
        }

        qDebug() << "Aubio: Detected audio start at" << (silenceStart / static_cast<double>(sampleRate)) << "seconds";

        // ═══════════════════════════════════════════════════════════════
        //  Pass 1: Onset Detection (Note Attack Detection)
        // ═══════════════════════════════════════════════════════════════
        // 定义敏感区域（前 5 秒使用更宽松的阈值）
        const uint_t sensitiveZoneSamples = sampleRate * 10;
        const float sensitiveThresholdMultiplier = 0.5f;  // 敏感区域阈值减半

        qDebug() << "Aubio: Starting onset detection...";

        // 循环逻辑优化：确保最后的数据被处理 (Padding/Flush)
        // 模仿文件读取：Read -> Check -> Pad -> Process
        
        uint_t i = silenceStart;
        bool fileFinished = false;

        qDebug() << "Aubio: Starting analysis loop (with padding/flush)...";

        while (true) {
            // 1. 模拟读取 (从 QVector 获取数据)
            uint_t readLen = 0;
            if (i < totalSamples) {
                uint_t remaining = totalSamples - i;
                readLen = (remaining >= hopSize) ? hopSize : remaining;
            } else {
                readLen = 0; // EOF
            }

            // 2. 填充数据到 aubioInput
            for (uint_t j = 0; j < readLen; ++j) {
                aubioInput->data[j] = sampleData[i + j];
            }

            // 3. 如果读完了 (Partial or EOF)
            if (readLen < hopSize) {
                if (!fileFinished) {
                    // 第一次发现读完了：填充 0 (Flush)，标记一下
                    for (uint_t j = readLen; j < hopSize; ++j) {
                        aubioInput->data[j] = 0.0f;
                    }
                    fileFinished = true;
                    // Debug: qDebug() << "Aubio: Flushing final buffer (padded zeros)";
                } else {
                    // 第二次还是读完状态：彻底退出
                    break;
                }
            }

            // 在敏感区域使用更宽松的阈值
            bool inSensitiveZone = (i < sensitiveZoneSamples);
            if (inSensitiveZone) {
                aubio_onset_set_threshold(onset, pitchThreshold * sensitiveThresholdMultiplier);
            } else {
                aubio_onset_set_threshold(onset, pitchThreshold);
            }

            // Detect onset
            aubio_onset_do(onset, aubioInput, aubioOutputOnset);

            // Check if onset detected
            if (fvec_get_sample(aubioOutputOnset, 0) > 0) {
                double onsetTime = aubio_onset_get_last_s(onset);

                // 防止重复检测（onset 之间最小间隔 0.05 秒）
                if (onsetTimes.isEmpty() || (onsetTime - onsetTimes.last() > 0.05)) {
                    onsetTimes.append(onsetTime);
                }
            }

            // Progress reporting
            if (totalSamples > 0) {
                uint_t progress = (uint_t)((double)i / totalSamples * 100.0);
                if (progress > 100) progress = 100;
                if (progress % 10 == 0) {
                    QMetaObject::invokeMethod(this, [this, progress]() {
                        emit progressChanged(static_cast<int>(progress));
                    });
                }
            }
            
            // Advance index
            i += hopSize;
        }

        qDebug() << "Aubio: Found" << onsetTimes.size() << "onsets";

        // ═══════════════════════════════════════════════════════════════
        //  Pass 2: Pitch Extraction with Smart Octave Correction
        // ═══════════════════════════════════════════════════════════════

        for (int onsetIdx = 0; onsetIdx < onsetTimes.size(); ++onsetIdx) {
            double onsetTime = onsetTimes[onsetIdx];
            uint_t onsetSample = static_cast<uint_t>(onsetTime * sampleRate);

            // 计算音符持续时间
            double noteDuration = 0.0;
            if (onsetIdx + 1 < onsetTimes.size()) {
                noteDuration = onsetTimes[onsetIdx + 1] - onsetTime;
            } else {
                noteDuration = static_cast<double>(totalSamples - onsetSample) / sampleRate;
            }

            // Skip if too close to end
            if (onsetSample + bufferSize >= totalSamples) continue;

            // ═══════════════════════════════════════════════════════════════
            //  RMS Check (在 onset 位置检查)
            // ═══════════════════════════════════════════════════════════════
            QVector<float> window(bufferSize);
            for (uint_t j = 0; j < bufferSize; ++j) {
                window[j] = sampleData[onsetSample + j];
            }

            double sumSq = 0;
            for (float s : window) sumSq += s * s;
            double rms = qSqrt(sumSq / bufferSize);

            bool inSensitiveZone = (onsetSample < sensitiveZoneSamples);
            float effectiveRmsThreshold = inSensitiveZone ? rmsThreshold * 0.5f : rmsThreshold;

            if (rms < effectiveRmsThreshold) {
                qDebug() << "Skipping onset at" << onsetTime << "due to low RMS:" << rms;
                continue;
            }

            // ═══════════════════════════════════════════════════════════════
            //  优化的采样策略：采样音符起音后稳定区（前15%）
            // ═══════════════════════════════════════════════════════════════
            // 问题：正弦波 Fade out 尾部变弱，频率计算会抖动偏高（+5~15Hz）
            //       D4(293Hz) 检测成 308Hz → 量化错误成 D#4(311Hz)
            // 解决：采样音符前 15% 位置（起音稳定区），避开尾音干扰
            // 【改进】：多点采样策略 (Multi-point Sampling)
            // 增加采样点以应对起音不稳定或中间有波动的情况
            // 0.15: Attack stable zone
            // 0.40: Mid-note (stable)
            // 0.70: Tail (check if sustained)
            QVector<double> samplePoints = {0.15, 0.40, 0.70}; 
            
            smpl_t finalDetectedPitch = 0;
            smpl_t finalConfidence = 0;
            bool passedGate = false;

            for (double point : samplePoints) {
                double sampleTime = onsetTime + noteDuration * point; 
                uint_t samplePos = static_cast<uint_t>(sampleTime * sampleRate);

                // Check bounds: bufferSize ensures we don't read past EOF
                if (samplePos + bufferSize >= totalSamples) continue;

                // Extract window
                for (uint_t j = 0; j < hopSize; ++j) {
                    aubioInput->data[j] = sampleData[samplePos + j];
                }

                aubio_pitch_do(pitch, aubioInput, aubioOutputPitch);
                smpl_t confidence = aubio_pitch_get_confidence(pitch);
                smpl_t val = fvec_get_sample(aubioOutputPitch, 0);

                // Check if this point is good
                // 1. Confidence > 0.7
                // 2. Pitch valid (50-5000)
                if (confidence >= 0.7f && val > 50 && val < 5000) {
                     finalConfidence = confidence;
                     finalDetectedPitch = val;
                     passedGate = true;
                     qDebug() << "Sampling at" << sampleTime << "s (" << (point*100) << "%) - SUCCESS: conf=" << confidence;
                     break; // Found a good sample!
                } else {
                     qDebug() << "Sampling at" << sampleTime << "s (" << (point*100) << "%) - FAILED: conf=" << confidence << "pitch=" << val;
                }
            }

            if (!passedGate) {
                 qDebug() << "CONFIDENCE GATE: All sample points rejected.";
                 continue;
            }

            // Assign for downstream logic
            smpl_t detectedPitch = finalDetectedPitch;
            smpl_t confidence = finalConfidence;

            // ═══════════════════════════════════════════════════════════════
            //  置信度门控 (Confidence Gate) - 关键！
            // ═══════════════════════════════════════════════════════════════
            // Aubio 计算出的每一个 pitch 都有一个 confidence
            // 只有当 Aubio "非常确定" 时，才采用这个 pitch

            // 置信度分级
            QString confidenceLevel;
            if (confidence >= 0.95f) {
                confidenceLevel = "EXCELLENT";  // 非常确定，直接采用
            } else if (confidence >= 0.90f) {
                confidenceLevel = "GOOD";       // 很确定，可以采用
            } else if (confidence >= 0.80f) {
                confidenceLevel = "FAIR";       // 勉强确定，谨慎使用
            } else {
                confidenceLevel = "POOR";       // 不确定，直接丢弃
            }

            qDebug() << "Raw detection: pitch=" << detectedPitch << "confidence=" << confidence
                     << "level=" << confidenceLevel;

            // ═══════════════════════════════════════════════════════════════
            //  严格的置信度过滤
            // ═══════════════════════════════════════════════════════════════
            // 注意：纯正弦波会让 YIN 算法"困惑"（缺乏谐波支撑）
            // 置信度会在 0.7-0.8 之间徘徊，所以阈值不能太严苛
            // Old strict check block removed (logic moved to multi-point sampling loop above)

            // 频率合理性检查
            if (detectedPitch <= 50 || detectedPitch >= 5000) {
                qDebug() << "CONFIDENCE GATE: Rejected - pitch out of valid range";
                continue;
            }

            // 通过置信度门控
            qDebug() << "CONFIDENCE GATE: Passed! Using pitch=" << detectedPitch
                     << "with confidence=" << confidence;

            // ═══════════════════════════════════════════════════════════════
            //  智能倍频纠正 - 映射到合理的音域
            // ═══════════════════════════════════════════════════════════════
            float finalPitch = detectedPitch;

            // 常见音域边界（扩展范围以包含更多情况）
            const float C3 = 130.81f;   // 低音下限
            const float C6 = 1046.50f;  // 高音上限

            // 找到最合适的倍频/分频
            float bestPitch = finalPitch;
            float bestDistance = qAbs(finalPitch - 261.63f);  // 默认参考：C4

            // 尝试不同的倍频 (÷4, ÷2, ×1, ×2, ×4, ×8)
            for (int multiplier = -4; multiplier <= 8; ++multiplier) {
                if (multiplier == 0) continue;  // ×1

                float testPitch;
                if (multiplier < 0) {
                    testPitch = finalPitch / qAbs(multiplier);
                } else if (multiplier == 1) {
                    testPitch = finalPitch;
                } else {
                    testPitch = finalPitch * multiplier;
                }

                // 检查是否在合理范围内
                if (testPitch >= C3 && testPitch <= C6) {
                    // 计算与常见音符的距离（C4, D4, E4, F4, G4, A4, B4）
                    float minDistance = 1000.0f;
                    const float commonNotes[] = {261.63f, 293.66f, 329.63f, 349.23f, 392.0f, 440.0f, 493.88f};
                    for (float note : commonNotes) {
                        float dist = qAbs(testPitch - note);
                        if (dist < minDistance) minDistance = dist;
                    }

                    if (minDistance < bestDistance) {
                        bestDistance = minDistance;
                        bestPitch = testPitch;
                    }
                }
            }

            finalPitch = bestPitch;

            qDebug() << "Pitch correction: raw=" << detectedPitch << "corrected=" << finalPitch;

            // 音高量化：吸附到最近的半音（解决308Hz→311Hz问题）
            finalPitch = quantizePitch(finalPitch);

            // 验证最终音高
            if (finalPitch > 60 && finalPitch < 2100) {
                MusicNote note;
                note.startTime = onsetTime;
                note.frequency = finalPitch;  // 已量化到标准半音
                note.noteName = midiToNoteName(static_cast<int>(qRound(freqToMidi(finalPitch))));
                note.duration = noteDuration;

                localResults.append(note);
                qDebug() << "Note added:" << note.noteName
                         << "at" << note.startTime << "s"
                         << "pitch:" << finalPitch << "Hz";
            }
        }

        // ─────────────────────────────────────────────────────────────
        //  Cleanup Aubio Objects
        // ─────────────────────────────────────────────────────────────
        cleanup();

        // ─────────────────────────────────────────────────────────────
        //  Post-processing: Filter short notes
        // ─────────────────────────────────────────────────────────────
        QVector<MusicNote> filteredResults;
        for (const auto &note : localResults) {
            if (note.duration >= minDuration) {
                filteredResults.append(note);
            }
        }

        // ─────────────────────────────────────────────────────────────
        //  Combined Logic: Scale Snap + Gap Merging (调性吸附 + 间隙融合)
        // ─────────────────────────────────────────────────────────────
        // 按照用户要求：在 Note Added 之前，同时处理调性量化和融合
        
        QVector<MusicNote> mergedResults;
        // Tuned: 0.05 -> 0.12 (Allow 120ms gaps to be merged if pitch is identical)
        // This helps merge "shaky" long notes while still respecting significant pauses (>120ms)
        double maxMergeGap = 0.12;      
        double minNoteDuration = 0.1;   // 最小有效时长 (0.1s)
        
        // Initialize Quantizer Model (Steve Jobs: Math, not patches)
        // Use global namespace classifier to distinguish from enum AnalysisEngine::MusicalScale
        // Also cast the enum value to the class enum type (assuming they match integers)
        ::MusicalScale scale((::MusicalScale::Type)m_musicalScale);
        
        // 状态变量
        int lastMidi = -999;
        
        // ... (continue loop)
        double lastEndTime = -999.0;
        
        for (auto &note : filteredResults) {
            // =========================================================
            // 步骤 1: 调性吸附 (Scale Snap) - Quantizer Model
            // =========================================================
            // 获取原始 MIDI (从频率)
            double rawMidi = freqToMidi(note.frequency);
            int roundedMidi = (int)qRound(rawMidi);
            
            // 使用数学模型寻找最近的合法音符
            int snappedMidi = scale.snapMidi(roundedMidi);
            
            // 如果发生了改变，记录一下
            if (snappedMidi != roundedMidi) {
                qDebug() << "Quantizer: Snapped" << roundedMidi << "->" << snappedMidi << "(" << midiToNoteName(snappedMidi) << ")";
                roundedMidi = snappedMidi;
            } else {
                // If it didn't snap, but we are in C Major mode, check why
                if (m_musicalScale == MusicalScale::CMajor && (roundedMidi % 12 == 1 || roundedMidi % 12 == 3 || roundedMidi % 12 == 6 || roundedMidi % 12 == 8 || roundedMidi % 12 == 10)) {
                     qDebug() << "Quantizer WARNING: Black key" << roundedMidi << "NOT snapped in C Major mode!";
                }
            }

            // 重新计算吸附后的频率 (为了 UI 显示准确)
            double finalPitch = midiToFreq(roundedMidi);
            note.frequency = finalPitch;
            note.noteName = midiToNoteName(roundedMidi); // Update Name for display

            // =========================================================
            // 步骤 2: 间隙计算 (Gap Calculation)
            // =========================================================
            // 对于第一个音符，使用一个较大的 gap 确保不合并
            double gap = (lastEndTime < 0) ? 999.0 : (note.startTime - lastEndTime);

            // =========================================================
            // 步骤 3: 智能融合逻辑 (Smart Merge)
            // 修正 Latency (Aubio 延迟补偿)
            double latencyOffset = 0.045; // ~45ms compensation (2048 samples @ 44.1k)
            note.startTime -= latencyOffset;
            if (note.startTime < 0) note.startTime = 0;

            // =========================================================
            // 【核心判断】
            // 1. 音高必须相同 (roundedMidi == lastMidi)
            // 2. 缝隙必须很小 (gap < maxMergeGap)
            
            // 3. 【Energy Check】检查结合处是否有能量“低谷/停顿”
            // 如果两个音符中间没有明显的静音（RMS持续较高），说明这可能是一个被误切的长音 -> 应该合并
            // 如果中间有静音（RMS低），说明是重复演奏 -> 应该断开
            bool hasEnergyGap = false;
            
            // 计算分割点附近的 RMS (取 +/- 50ms)
            uint_t splitSample = static_cast<uint_t>((note.startTime + latencyOffset) * sampleRate); // Use original raw time for data lookup
            uint_t checkWin = sampleRate * 0.05; // 50ms window
            
            if (splitSample > checkWin && splitSample + checkWin < static_cast<uint_t>(totalSamples)) {
                double minLocalRms = 1.0;
                // Scan strictly AT the split point (gap between notes)
                // note.startTime is the detected onset of the NEW note.
                // We look slightly before it (tail of old note) vs slightly after (head of new note)
                // Actually, just looking at the "gap" region. 
                // Since gap is usually ~0 in false splits, we scan the surroundings of the onset.
                
                uint_t scanStart = splitSample - checkWin;
                uint_t scanEnd = splitSample + checkWin;
                
                // Find minimum RMS in this transition window
                for (uint_t k = scanStart; k < scanEnd; k += hopSize) {
                    double sumSq = 0;
                    for (uint_t w = 0; w < hopSize; ++w) sumSq += sampleData[k+w] * sampleData[k+w];
                    double val = qSqrt(sumSq / hopSize);
                    if (val < minLocalRms) minLocalRms = val;
                }
                
                // Threshold: If min RMS drops below 20% of the peak of the new note? 
                // Or absolute threshold? Using absolute silence threshold (-50dB ~ 0.003)
                // Let's use a relative check.
                if (minLocalRms < 0.01) { // -40dB approx
                    hasEnergyGap = true;
                }
            }

            // 4. 【新策略】
            // 合并条件：音高相同 && (缝隙极小 || (缝隙小 && 没有能量断层))
            // 也就是：只有当“既有缝隙，又有能量断层”时，才视为两个音。否则视为一个音。
            
            bool shouldMerge = (roundedMidi == lastMidi && gap < maxMergeGap);
            
            // Refinement: If Gap is "Zero" (legato/false split), verify energy.
            if (shouldMerge) {
                // If we detected an energy gap, VETO the merge (force split)
                // But only if notes are long enough to justify it (bothLong)
                
                 bool bothLong = (mergedResults.isEmpty()) ? false 
                          : (mergedResults.last().duration > 0.2 && note.duration > 0.2);

                if (bothLong && hasEnergyGap) {
                    shouldMerge = false; // Respect the silence -> Split
                }
            }

            if (shouldMerge) {
                // --- 执行融合 (MERGE) ---
                if (mergedResults.isEmpty()) continue; // Safety check

                MusicNote &lastNote = mergedResults.last();
                
                // 动作：只延长上一个音符的持续时间
                // 计算新的结束时间
                double newEndTime = note.startTime + note.duration;
                
                // lastNote.duration = (newEndTime - lastNote.startTime)
                lastNote.duration = newEndTime - lastNote.startTime;
                
                // 更新最后结束时间
                lastEndTime = newEndTime;

            } else {
                // --- 创建新音符 (NEW) ---
                
                // 【过滤短杂音】：如果这个新音符太短（小于 0.1秒）
                 if (note.duration < minNoteDuration) {
                     // Skip
                } else {
                     mergedResults.append(note);
                     
                     // 更新记录
                     lastMidi = roundedMidi;
                     lastEndTime = note.startTime + note.duration;
                }
            }
        }

        // ─────────────────────────────────────────────────────────────
        //  Post-Processing Filter (后处理过滤器) - 专业软件风格
        // ─────────────────────────────────────────────────────────────
        // 调式吸附已在 quantizePitch() 中完成
        // 这里只做物理过滤：短音、滑音
        const double MIN_MELODY_DURATION = 0.1;  // 100ms 最小时长
        QVector<MusicNote> finalNotes;
        int filteredShort = 0;
        int filteredSlide = 0;

        for (int i = 0; i < mergedResults.size(); ++i) {
            const MusicNote &currentNote = mergedResults[i];

            // ─────────────────────────────────────────────────────────────
            //  1. 最小时长过滤
            // ─────────────────────────────────────────────────────────────
            if (currentNote.duration < MIN_MELODY_DURATION) {
                qDebug() << "Filtered short note:" << currentNote.noteName
                         << "duration=" << currentNote.duration << "s (< 0.1s)";
                filteredShort++;
                continue;
            }

            // ─────────────────────────────────────────────────────────────
            //  2. 滑音检测 (Slide Detection)
            // ─────────────────────────────────────────────────────────────
            // 如果音符很短（<150ms）且和前后音符只差半音，99%是滑音/过渡音
            if (currentNote.duration < 0.15 && i > 0 && i < mergedResults.size() - 1) {
                const MusicNote &prevNote = mergedResults[i - 1];
                const MusicNote &nextNote = mergedResults[i + 1];

                // 计算音高差距（以半音为单位）
                double prevMidi = freqToMidi(prevNote.frequency);
                double currMidi = freqToMidi(currentNote.frequency);
                double nextMidi = freqToMidi(nextNote.frequency);

                bool closeToPrev = qAbs(currMidi - prevMidi) <= 1.5;  // 和前一音差≤1.5半音
                bool closeToNext = qAbs(currMidi - nextMidi) <= 1.5;  // 和后一音差≤1.5半音

                if (closeToPrev && closeToNext) {
                    qDebug() << "Filtered slide note:" << currentNote.noteName
                             << "duration=" << currentNote.duration << "s"
                             << "between" << prevNote.noteName << "and" << nextNote.noteName;
                    filteredSlide++;
                    continue;
                }
            }

            // ─────────────────────────────────────────────────────────────
            //  3. 通过检查，加入最终列表
            // ─────────────────────────────────────────────────────────────
            finalNotes.append(currentNote);
        }

        qDebug() << "Aubio: Final result count:" << finalNotes.size()
                 << "(merged=" << mergedResults.size()
                 << "short=" << filteredShort
                 << "slide=" << filteredSlide << ")";

        // Thread-safe update
        QMetaObject::invokeMethod(this, [this, finalNotes]() {
            m_results = finalNotes;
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

double AnalysisEngine::freqToMidi(double freq)
{
    if (freq <= 0) return 0;
    return 69 + 12 * qLn(freq / 440.0) / qLn(2.0);
}

double AnalysisEngine::midiToFreq(double midi)
{
    // A4 = 440Hz = MIDI 69
    // freq = 440 * 2^((midi - 69) / 12)
    return 440.0 * qPow(2.0, (midi - 69.0) / 12.0);
}

double AnalysisEngine::quantizePitch(double freq)
{
    // 音高量化：吸附到最近的半音，然后应用调式吸附
    // 1. 频率 → MIDI（可能有小数）
    // 2. 四舍五入到最近的半音
    // 3. 【关键】应用调式量化（黑键→白键）
    // 4. 重新计算频率（UI显示正确）

    // Debug: Print current scale
    qDebug() << "DEBUG: analyzeWithAubio started. Scale Mode:" << (int)m_musicalScale;
    
    if (freq <= 0) return 0;

    double midi = freqToMidi(freq);
    int roundedMidi = qRound(midi);  // 四舍五入到最近的半音

    // 应用调式吸附（黑键→白键，自动消除滑音干扰）
    roundedMidi = quantizeToScale(roundedMidi, m_musicalScale);

    double quantizedFreq = midiToFreq(roundedMidi);

    qDebug() << "Pitch quantization:"
             << "raw=" << freq << "Hz"
             << "midi=" << midi
             << "scale_quantized=" << roundedMidi
             << "final=" << quantizedFreq << "Hz";

    return quantizedFreq;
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

int AnalysisEngine::quantizeToScale(int midi, MusicalScale scale)
{
    // 调式吸附：将黑键/调外音符吸附到调内音符
    // 这样滑音会自动合并（G#4 → G4，与前一个G4合并）

    if (scale == MusicalScale::Chromatic) {
        return midi;  // 半音阶：不做任何吸附
    }

    int noteClass = midi % 12;  // 0=C, 1=C#, 2=D, ..., 11=B
    if (noteClass < 0) noteClass += 12;

    // C大调黑键表: 1(C#), 3(D#), 6(F#), 8(G#), 10(A#)
    bool isBlackKey = (noteClass == 1 || noteClass == 3 || noteClass == 6 ||
                       noteClass == 8 || noteClass == 10);

    if (scale == MusicalScale::CMajor && isBlackKey) {
        // 策略：向下取整 (Snap Down)
        // G#(8) -> G(7), D#(3) -> D(2)
        // 完美消除滑音带来的升号干扰
        qDebug() << "C Major snap: MIDI" << midi << "noteClass" << noteClass << "->" << (midi - 1);
        return midi - 1;
    }

    if (scale == MusicalScale::GMajor) {
        // G大调允许：F#(6)，其他黑键向下吸附
        // C#(1)->C(0), D#(3)->D(2), G#(8)->G(7), A#(10)->A(9)
        if (noteClass == 1 || noteClass == 3 || noteClass == 8 || noteClass == 10) {
            qDebug() << "G Major snap: MIDI" << midi << "noteClass" << noteClass << "->" << (midi - 1);
            return midi - 1;
        }
        // F(5) -> F#(6) 向上吸附
        if (noteClass == 5) {
            qDebug() << "G Major snap: MIDI" << midi << "noteClass" << noteClass << "->" << (midi + 1);
            return midi + 1;
        }
    }

    if (scale == MusicalScale::Pentatonic) {
        // 五声调式：C, D, E, G, A (0, 2, 4, 7, 9)
        // 其他音符吸附到最近的五声音符
        // C#(1)->C(0), D#(3)->D(2)或E(4), F(5)->E(4)或G(7), F#(6)->G(7), G#(8)->G(7)或A(9), A#(10)->A(9), B(11)->A(9)或下一八度C

        // 简单策略：向下吸附到最近的五声音符
        if (noteClass == 1) return midi - 1;      // C# -> C
        if (noteClass == 3) return midi - 1;      // D# -> D
        if (noteClass == 5) return midi - 1;      // F -> E
        if (noteClass == 6) return midi + 1;      // F# -> G
        if (noteClass == 8) return midi - 1;      // G# -> G
        if (noteClass == 10) return midi - 1;     // A# -> A
        if (noteClass == 11) return midi - 2;     // B -> A
    }

    return midi;  // 默认不吸附
}


void AnalysisEngine::isolateAudio(const IsolationParams &params)
{
    // ═══════════════════════════════════════════════════════════════
    //  Native C++ Implementation (No Python Dependency)
    // ═══════════════════════════════════════════════════════════════
    
    // Run in background thread to avoid blocking UI during large file I/O
    (void)QtConcurrent::run([this, params]() {
        qDebug() << "Isolating audio:" << params.inputPath << "->" << params.outputPath;
        qDebug() << "Range:" << params.t_start << "-" << params.t_end;
        
        // Use our native WavUtils class
        if (WavUtils::sliceWav(params.inputPath, params.outputPath, params.t_start, params.t_end)) {
            // Success
             QMetaObject::invokeMethod(this, [this, params]() {
                emit audioIsolated(params.outputPath);
            });
        } else {
            // Failure
            QMetaObject::invokeMethod(this, [this]() {
                emit pythonError("Native WAV slicing failed. Please check if input is a valid WAV file.");
            });
        }
    });
}

void AnalysisEngine::deleteNote(int index)
{
    if (index >= 0 && index < m_results.size()) {
        m_results.removeAt(index);
    }
}

