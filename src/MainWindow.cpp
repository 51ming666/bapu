#include "MainWindow.h"
#include "MainWindow.h"
#include "AudioReader.h"
#include "AnalysisEngine.h"
#include "WaveformView.h"
#include "NoteTableView.h"
#include "CodeGenerator.h"

#include <QMediaPlayer>
#include <QAudioOutput>
#include <QMenuBar>
#include <QFileDialog>
#include <QMessageBox>
#include <QStatusBar>
#include <QVBoxLayout>
#include <QSplitter>
#include <QApplication>
#include <QDir>
#include <QTemporaryFile>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    // Initialize Modules
    m_audioReader = new AudioReader(this);
    m_analysisEngine = new AnalysisEngine(this);

    // Initialize Player
    m_player = new QMediaPlayer(this);
    m_audioOutput = new QAudioOutput(this);
    m_audioOutput->setVolume(1.0); // Ensure full volume
    m_player->setAudioOutput(m_audioOutput);
    
    m_player->setAudioOutput(m_audioOutput);
    
    connect(m_player, &QMediaPlayer::positionChanged, [this](qint64 pos) {
        if (m_waveformView) {
            m_waveformView->setCursorPosition(pos / 1000.0);
        }
    });

    connect(m_audioReader, &AudioReader::finished, this, &MainWindow::onAudioLoaded);
    connect(m_analysisEngine, &AnalysisEngine::analysisFinished, this, &MainWindow::onAnalysisFinished);
    
    // Python Integrations
    connect(m_analysisEngine, &AnalysisEngine::audioIsolated, this, &MainWindow::onAudioIsolated);
    connect(m_analysisEngine, &AnalysisEngine::pythonError, this, &MainWindow::onPythonError);

    setupUi();

    connect(m_waveformView, &WaveformView::seekRequested, [this](double seconds) {
        if (m_player) {
            m_player->setPosition(static_cast<qint64>(seconds * 1000));
        }
    });

    connect(m_waveformView, &WaveformView::selectionMade, this, &MainWindow::onSelectionMade);
    connect(m_waveformView, &WaveformView::contextMenuRequested, this, &MainWindow::onWaveformContextMenu);
    connect(m_waveformView, &WaveformView::noteDeleted, this, &MainWindow::onNoteDeleted);
    
    // Set Icon
    setWindowIcon(QIcon(":/resources/icon.png"));
    
    applyStyle();
}

MainWindow::~MainWindow()
{
}

void MainWindow::setupUi()
{
    // ═══════════════════════════════════════════════════════════════
    //  Modern Layout with Professional Spacing
    // ═══════════════════════════════════════════════════════════════
    resize(1400, 900);
    setWindowTitle(tr("Bapu - 专业音频扒谱工具"));

    createActions();
    createMenus();

    // ═══════════════════════════════════════════════════════════════
    //  Central Widget with improved margins
    // ═══════════════════════════════════════════════════════════════
    QWidget *centralWidget = new QWidget(this);
    centralWidget->setObjectName("CentralWidget");
    QVBoxLayout *mainLayout = new QVBoxLayout(centralWidget);
    mainLayout->setContentsMargins(16, 16, 16, 12);  // More breathing room
    mainLayout->setSpacing(12);                      // Consistent spacing

    // ═══════════════════════════════════════════════════════════════
    //  Main Vertical Splitter
    // ═══════════════════════════════════════════════════════════════
    QSplitter *splitter = new QSplitter(Qt::Vertical, centralWidget);
    splitter->setHandleWidth(1);                      // Thinner, modern divider
    splitter->setChildrenCollapsible(false);          // Prevent collapse

    // ═══════════════════════════════════════════════════════════════
    //  Waveform Section
    // ═══════════════════════════════════════════════════════════════
    m_waveformView = new WaveformView(splitter);
    m_waveformView->setMinimumHeight(220);            // Slightly larger for better visibility
    splitter->addWidget(m_waveformView);

    // ═══════════════════════════════════════════════════════════════
    //  Note Table Section
    // ═══════════════════════════════════════════════════════════════
    m_noteTableView = new NoteTableView(splitter);
    splitter->addWidget(m_noteTableView);

    // Splitter ratio - waveform gets 40%, table gets 60%
    splitter->setStretchFactor(0, 2);
    splitter->setStretchFactor(1, 3);

    mainLayout->addWidget(splitter);
    setCentralWidget(centralWidget);

    // ═══════════════════════════════════════════════════════════════
    //  Status Bar - Let QSS handle styling
    // ═══════════════════════════════════════════════════════════════
    statusLabel = new QLabel(tr("就绪 | 加载音频或选择示例开始"));
    statusBar()->addWidget(statusLabel, 1);            // Expand to fill space
}

void MainWindow::applyStyle()
{
    // ═══════════════════════════════════════════════════════════════
    // ═══════════════════════════════════════════════════════════════

    QFile file(":/style.qss");
    if (file.open(QFile::ReadOnly)) {
        QString qss = QLatin1String(file.readAll());
        this->setStyleSheet(qss);
        file.close();
        qDebug() << "Style loaded from resource";
    } else {
        // Fallback or attempt to load from local file system for dev
        QFile localFile("resources/style.qss");
        if (localFile.open(QFile::ReadOnly)) {
             QString qss = QLatin1String(localFile.readAll());
             this->setStyleSheet(qss);
             localFile.close();
             qDebug() << "Style loaded from local file";
        } else {
             qWarning() << "Failed to load style.qss from resource or local file";
        }
    }
}

void MainWindow::createActions()
{
    // Open File
    openAction = new QAction(tr("打开音频 (&O)..."), this);
    openAction->setIcon(style()->standardIcon(QStyle::SP_DialogOpenButton));
    openAction->setShortcut(QKeySequence::Open);
    openAction->setStatusTip(tr("打开一个音频文件进行分析"));
    connect(openAction, &QAction::triggered, this, &MainWindow::openFile);

    // Export Code
    exportAction = new QAction(tr("导出 C 代码 (&E)..."), this);
    exportAction->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));
    exportAction->setShortcut(QKeySequence::Save);
    exportAction->setStatusTip(tr("将识别结果导出为 STM32 代码"));
    connect(exportAction, &QAction::triggered, this, &MainWindow::exportCode);
    exportAction->setEnabled(false); // Enable after analysis

    exportSelAction = new QAction(tr("导出选区 C 代码"), this);
    exportSelAction->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));
    exportSelAction->setStatusTip(tr("导出当前选区的 C 代码"));
    connect(exportSelAction, &QAction::triggered, this, &MainWindow::exportSelectionCode);
    exportSelAction->setEnabled(false);

    // Isolate Action
    isolateAction = new QAction(tr("隔离选区音频"), this);
    isolateAction->setEnabled(false);
    connect(isolateAction, &QAction::triggered, [this]() {
         // Logic to isolate
         if (m_pendingSelection.hasSelection) {
             AnalysisEngine::IsolationParams params;
             params.inputPath = m_currentAudioPath;
             params.outputPath = QDir::tempPath() + "/bapu_isolated.wav";
             params.t_start = m_pendingSelection.t_start;
             params.t_end = m_pendingSelection.t_end;
             params.f_min = m_pendingSelection.f_min;
             params.f_max = m_pendingSelection.f_max;
             
             m_analysisEngine->isolateAudio(params);
         }
    });

    // Playback
    playAction = new QAction(tr("播放/暂停 (&P)"), this);
    playAction->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    playAction->setShortcut(Qt::Key_Space);
    connect(playAction, &QAction::triggered, this, &MainWindow::togglePlayback);

    // Stop/Reset
    stopAction = new QAction(tr("停止/重置"), this);
    stopAction->setIcon(style()->standardIcon(QStyle::SP_MediaStop));
    connect(stopAction, &QAction::triggered, this, &MainWindow::stopPlayback);

    // Quantize
    quantizeAction = new QAction(tr("对齐节拍 (Quantize)"), this);
    quantizeAction->setIcon(style()->standardIcon(QStyle::SP_BrowserReload)); // Re-process icon
    connect(quantizeAction, &QAction::triggered, this, &MainWindow::applyQuantization);

    // Example
    exampleAction = new QAction(tr("加载示例音频"), this);
    exampleAction->setIcon(style()->standardIcon(QStyle::SP_DialogHelpButton));
    connect(exampleAction, &QAction::triggered, this, [this]() {
        // Copy from resource to temp because QAudioDecoder needs local file
        QString tempPath = QDir::temp().filePath("bapu_example_twinkle.wav");
        if (QFile::exists(tempPath)) QFile::remove(tempPath);
        if (QFile::copy(":/resources/example.wav", tempPath)) {
            QFile::setPermissions(tempPath, QFile::ReadOwner | QFile::WriteOwner);
            m_currentAudioPath = tempPath;
            statusLabel->setText(tr("正在加载示例音频..."));
            m_audioReader->loadAudio(m_currentAudioPath);
            setWindowTitle("Bapu Transcription - Example Audio");
            
            // Fix: Set player source immediately so Play button works
            m_player->setSource(QUrl::fromLocalFile(m_currentAudioPath));
        } else {
            statusLabel->setText(tr("无法加载示例资源"));
        }
    });
}

void MainWindow::createMenus()
{
    // ═══════════════════════════════════════════════════════════════
    //  Menu Bar Configuration
    // ═══════════════════════════════════════════════════════════════
    QMenu *fileMenu = menuBar()->addMenu(tr("文件 (&F)"));
    fileMenu->addAction(openAction);
    fileMenu->addAction(exampleAction);
    fileMenu->addAction(exportAction);
    fileMenu->addSeparator();
    fileMenu->addAction(tr("退出 (&X)"), this, &QWidget::close);

    // ═══════════════════════════════════════════════════════════════
    //  Main Toolbar - Professional Audio Software Layout
    // ═══════════════════════════════════════════════════════════════
    QToolBar *toolbar = addToolBar("Main Toolbar");
    toolbar->setMovable(false);
    toolbar->setIconSize(QSize(18, 18));  // Slightly smaller, more refined
    toolbar->setContentsMargins(0, 4, 8, 4);  // Better padding

    // ─────────────────────────────────────────────────────────────
    //  File Operations Group
    // ─────────────────────────────────────────────────────────────
    toolbar->addAction(openAction);
    toolbar->addAction(exampleAction);
    toolbar->addSeparator();

    // ─────────────────────────────────────────────────────────────
    //  Analysis Parameters Group
    // ─────────────────────────────────────────────────────────────
    // Threshold Control
    auto *thresholdLabel = new QLabel(tr("灵敏度"));
    thresholdLabel->setToolTip(tr("音高检测阈值 - 越小越敏感，但可能产生误检"));
    toolbar->addWidget(thresholdLabel);
    thresholdSpinBox = new QDoubleSpinBox(this);
    thresholdSpinBox->setRange(0.01, 0.5);
    thresholdSpinBox->setSingleStep(0.01);
    thresholdSpinBox->setDecimals(2);
    thresholdSpinBox->setValue(0.15);
    thresholdSpinBox->setToolTip(tr("YIN 算法阈值 (推荐 0.15-0.20)"));
    thresholdSpinBox->setFixedWidth(100);  // Wider for full visibility
    toolbar->addWidget(thresholdSpinBox);

    // RMS Control
    auto *rmsLabel = new QLabel(tr("  响度阈值"));
    rmsLabel->setToolTip(tr("RMS 能量阈值 - 过滤低音量噪音"));
    toolbar->addWidget(rmsLabel);
    rmsSpinBox = new QDoubleSpinBox(this);
    rmsSpinBox->setRange(0.001, 0.1);
    rmsSpinBox->setSingleStep(0.001);
    rmsSpinBox->setDecimals(3);
    rmsSpinBox->setValue(0.005);
    rmsSpinBox->setToolTip(tr("RMS 阈值 (推荐 0.003-0.010)"));
    rmsSpinBox->setFixedWidth(110);  // Wider for 3 decimal places
    toolbar->addWidget(rmsSpinBox);

    // Duration Control
    auto *durationLabel = new QLabel(tr("  最短时长"));
    durationLabel->setToolTip(tr("音符最短持续时间 - 过滤瞬态噪音"));
    toolbar->addWidget(durationLabel);
    durationSpinBox = new QDoubleSpinBox(this);
    durationSpinBox->setRange(0.01, 0.5);
    durationSpinBox->setSingleStep(0.01);
    durationSpinBox->setDecimals(2);
    durationSpinBox->setValue(0.08);
    durationSpinBox->setToolTip(tr("最短时长秒数 (推荐 0.05-0.10)"));
    durationSpinBox->setFixedWidth(100);  // Wider for full visibility
    toolbar->addWidget(durationSpinBox);

    // Key/Scale Selection
    auto *keyLabel = new QLabel(tr("  调性"));
    keyLabel->setToolTip(tr("调式/音阶设置 - 黑键自动吸附到调内音符"));
    toolbar->addWidget(keyLabel);
    keyComboBox = new QComboBox(this);
    keyComboBox->addItem(tr("半音阶 (通用)"), static_cast<int>(AnalysisEngine::MusicalScale::Chromatic));
    keyComboBox->addItem(tr("C大调 (白键)"), static_cast<int>(AnalysisEngine::MusicalScale::CMajor));
    keyComboBox->addItem(tr("G大调 (+F#)"), static_cast<int>(AnalysisEngine::MusicalScale::GMajor));
    keyComboBox->addItem(tr("五声调式"), static_cast<int>(AnalysisEngine::MusicalScale::Pentatonic));
    keyComboBox->setCurrentIndex(0);  // 默认半音阶
    keyComboBox->setToolTip(tr("选择调式，黑键会自动吸附到调内音符（滑音自动合并）"));
    connect(keyComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int index) {
        int scaleValue = keyComboBox->itemData(index).toInt();
        m_analysisEngine->setMusicalScale(static_cast<AnalysisEngine::MusicalScale>(scaleValue));
        qDebug() << "Key/Scale changed to:" << keyComboBox->currentText() << "scale:" << scaleValue
                 << "(Note: Requires re-analysis to apply to new audio)";
    });
    toolbar->addWidget(keyComboBox);

    // Re-analyze Button
    QAction *refreshAct = new QAction(style()->standardIcon(QStyle::SP_BrowserReload), tr("  重新识别"), this);
    refreshAct->setToolTip(tr("使用当前参数重新分析音频"));
    connect(refreshAct, &QAction::triggered, this, &MainWindow::runAnalysis);
    toolbar->addAction(refreshAct);

    toolbar->addSeparator();

    // ─────────────────────────────────────────────────────────────
    //  Playback Controls Group
    // ─────────────────────────────────────────────────────────────
    toolbar->addAction(playAction);
    toolbar->addAction(stopAction);
    toolbar->addSeparator();

    // ─────────────────────────────────────────────────────────────
    //  Tempo & Quantization Group
    // ─────────────────────────────────────────────────────────────
    auto *bpmLabel = new QLabel(tr("  BPM"));
    bpmLabel->setToolTip(tr("节拍 - 用于时值量化和代码生成"));
    toolbar->addWidget(bpmLabel);
    bpmSpinBox = new QSpinBox(this);
    bpmSpinBox->setRange(40, 240);
    bpmSpinBox->setValue(120);
    bpmSpinBox->setToolTip(tr("每分钟拍数 (常见值: 60-180)"));
    bpmSpinBox->setFixedWidth(90);  // Wider for 3-digit BPM values
    toolbar->addWidget(bpmSpinBox);
    toolbar->addAction(quantizeAction);

    // ─────────────────────────────────────────────────────────────
    //  Export Actions Group
    // ─────────────────────────────────────────────────────────────
    toolbar->addSeparator();
    toolbar->addAction(exportAction);
    toolbar->addAction(exportSelAction);
    toolbar->addAction(isolateAction);

    // ═══════════════════════════════════════════════════════════════
    //  Status Bar & Progress
    // ═══════════════════════════════════════════════════════════════
    progressBar = new QProgressBar();
    progressBar->setRange(0, 100);
    progressBar->setValue(0);
    progressBar->setFixedWidth(180);
    progressBar->setVisible(false);
    progressBar->setTextVisible(true);
    progressBar->setFormat(" %p%");  // Show percentage

    statusBar()->addWidget(progressBar);  // Progress bar first (right-aligned)
    statusBar()->addWidget(statusLabel, 1);  // Label fills remaining space

    // ═══════════════════════════════════════════════════════════════
    //  Analysis Progress Connection
    // ═══════════════════════════════════════════════════════════════
    connect(m_analysisEngine, &AnalysisEngine::progressChanged, this, [this](int percent){
        progressBar->setVisible(true);
        progressBar->setValue(percent);
    });

    connect(m_analysisEngine, &AnalysisEngine::analysisFinished, this, [this](){
        progressBar->setVisible(false);
    });
}

void MainWindow::openFile()
{
    QString fileName = QFileDialog::getOpenFileName(this,
        tr("选择音频文件"), "",
        tr("音频文件 (*.wav *.mp3 *.aac *.m4a *.flac *.ogg);;所有文件 (*)"));

    if (fileName.isEmpty())
        return;

    statusLabel->setText(tr("正在加载: %1").arg(fileName));
    
    // Start Loading
    m_currentAudioPath = fileName;
    m_currentAudioPath = fileName;
    qDebug() << "DEBUG: Loading audio file:" << fileName;
    m_audioReader->loadAudio(fileName);
    
    // Reset Views
    m_waveformView->clear();
    isolateAction->setEnabled(false);
    m_pendingSelection.hasSelection = false;
    
    // Prepare Player
    m_player->setSource(QUrl::fromLocalFile(fileName));
}

void MainWindow::onAudioLoaded(bool success)
{
    if (!success) {
        QMessageBox::critical(this, tr("错误"), 
            tr("无法加载音频:\n%1").arg(m_audioReader->getErrorString()));
        statusLabel->setText(tr("加载失败"));
        return;
    }

    statusLabel->setText(tr("音频加载成功. 正在分析..."));
    
    // Start Analysis
    // Start Analysis
    qDebug() << "DEBUG: Setting samples in WaveformView";
    m_waveformView->setSamples(m_audioReader->getSamples(), m_audioReader->getSampleRate());
    
    runAnalysis();
}

// Helper to run analysis with current params
void MainWindow::runAnalysis()
{
    if (!m_audioReader || m_audioReader->getSamples().isEmpty()) return;

    statusLabel->setText(tr("正在分析..."));
    progressBar->setValue(0);
    progressBar->setVisible(true);
    
    // Disable things
    exportAction->setEnabled(false);
    exportSelAction->setEnabled(false);
    isolateAction->setEnabled(false);

    float pitchThresh = thresholdSpinBox->value();
    float rmsThresh = rmsSpinBox->value();
    double minDur = durationSpinBox->value();
    int sampleRate = m_audioReader->getSampleRate();

    qDebug() << "DEBUG: Starting Analysis with threshold:" << pitchThresh;
    m_analysisEngine->analyze(m_audioReader->getSamples(), sampleRate, pitchThresh, rmsThresh, minDur);
}

void MainWindow::onAnalysisFinished()
{
    qDebug() << "DEBUG: Analysis Finished Signal Received";
    const auto &results = m_analysisEngine->getResults();
    statusLabel->setText(tr("分析完成. 找到 %1 个音符.").arg(results.size()));
    
    m_noteTableView->setNotes(results);
    m_waveformView->setNotes(results);

    if (!results.isEmpty()) {
        exportAction->setEnabled(true);
        exportSelAction->setEnabled(true); // Should depend on selection but enabling here is safe
    }
}

void MainWindow::exportCode()
{
    const auto &notes = m_analysisEngine->getResults();
    if (notes.isEmpty()) return;

    QString fileName = QFileDialog::getSaveFileName(this, tr("导出 C 代码"), 
        "song.c", tr("C Source Files (*.c)"));
        
    if (fileName.isEmpty()) return;
    
    QString code = CodeGenerator::generateCFile(notes, "audio_file.wav", bpmSpinBox->value());
    
    QFile file(fileName);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&file);
        out << code;
        file.close();
        statusLabel->setText(tr("成功导出到 %1").arg(fileName));
        QMessageBox::information(this, tr("导出成功"), tr("代码已生成!"));
    } else {
        QMessageBox::critical(this, tr("错误"), tr("无法保存文件!"));
    }
}

void MainWindow::togglePlayback()
{
    if (m_player->playbackState() == QMediaPlayer::PlayingState) {
        m_player->pause();
        statusLabel->setText(tr("暂停"));
    } else {
        // If we have a selection, we play that (isolated)
        if (m_pendingSelection.hasSelection) {
             playIsolatedAudio();
        } else {
             // Play from start (reset source to original in case we were playing separated audio)
             if (!m_currentAudioPath.isEmpty()) {
                 m_player->setSource(QUrl::fromLocalFile(m_currentAudioPath));
                 m_player->setPosition(0);
                 m_player->play();
                 statusLabel->setText(tr("播放中..."));
             } else {
                 statusLabel->setText(tr("未加载音频"));
             }
        }
    }
}



void MainWindow::onSelectionMade(double t_start, double t_end, double f_min, double f_max)
{
    m_pendingSelection.t_start = t_start;
    m_pendingSelection.t_end = t_end;
    m_pendingSelection.f_min = f_min;
    m_pendingSelection.f_max = f_max;
    m_pendingSelection.hasSelection = true;
    
    m_pendingSelection.hasSelection = true;
    
    // isolateAction removed
    statusLabel->setText(tr("已选择区域: %.2fs - %.2fs, %.0fHz - %.0fHz").arg(t_start).arg(t_end).arg(f_min).arg(f_max));
}

void MainWindow::playIsolatedAudio()
{
    if (!m_pendingSelection.hasSelection) return;
    
    statusLabel->setText(tr("正在分离音频 (Python Processing)..."));
    
    AnalysisEngine::IsolationParams params;
    params.inputPath = m_currentAudioPath;
    params.outputPath = QDir::tempPath() + "/bapu_isolated_play.wav";
    params.t_start = m_pendingSelection.t_start;
    params.t_end = m_pendingSelection.t_end;
    params.f_min = m_pendingSelection.f_min;
    params.f_max = m_pendingSelection.f_max;
    
    m_analysisEngine->isolateAudio(params);
}

void MainWindow::onAudioIsolated(const QString &outputPath)
{
    statusLabel->setText(tr("分离完成! 正在播放..."));
    m_player->setSource(QUrl::fromLocalFile(outputPath));
    m_player->play();
}

void MainWindow::onPythonError(const QString &msg)
{
    statusLabel->setText(tr("Python 错误"));
    QMessageBox::warning(this, tr("Python Error"), msg);
}

void MainWindow::onWaveformContextMenu(const QPoint &pos)
{
    QMenu menu(this);
    
    // Play Action
    if (m_pendingSelection.hasSelection) {
        menu.addAction(tr("播放选区"), this, &MainWindow::playIsolatedAudio);
    } else {
        menu.addAction(tr("从头播放"), this, &MainWindow::togglePlayback);
    }
    
    menu.addSeparator();
    
    // Identify Selection
    QAction *identifyAction = menu.addAction(tr("识别选区 (&I)"), this, &MainWindow::analyzeSelection);
    identifyAction->setEnabled(m_pendingSelection.hasSelection);

    // Export Selection
    QAction *exportSelAction = menu.addAction(tr("导出选区代码 (&E)..."), this, &MainWindow::exportSelectionCode);
    
    // Enable export if we have results AND a selection
    bool hasResults = !m_analysisEngine->getResults().isEmpty();
    exportSelAction->setEnabled(m_pendingSelection.hasSelection && hasResults);

    menu.addSeparator();
    
    // Cancel Selection
    if (m_pendingSelection.hasSelection) {
        menu.addAction(tr("取消选区"), this, &MainWindow::cancelSelection);
    }

    menu.exec(pos);
}

void MainWindow::analyzeSelection()
{
    if (!m_pendingSelection.hasSelection) return;
    
    // Calculate range
    double t_start = m_pendingSelection.t_start;
    double t_end = m_pendingSelection.t_end;
    
    // Get Audio
    const auto &fullSamples = m_audioReader->getSamples();
    int sampleRate = m_audioReader->getSampleRate();
    
    // Safety check
    if (sampleRate <= 0) return;

    int startIdx = static_cast<int>(t_start * sampleRate);
    int endIdx = static_cast<int>(t_end * sampleRate);
    
    if (startIdx < 0) startIdx = 0;
    if (endIdx > fullSamples.size()) endIdx = fullSamples.size();
    
    if (startIdx >= endIdx) return;
    
    QVector<float> slice = fullSamples.mid(startIdx, endIdx - startIdx);
    
    statusLabel->setText(tr("正在分析选区 (%.2fs - %.2fs)...").arg(t_start).arg(t_end));
    
    // Analyze slice (Timestamps will start from 0, suitable for new clip)
    float pitchThresh = thresholdSpinBox->value();
    float rmsThresh = rmsSpinBox->value();
    double minDur = durationSpinBox->value();
    
    m_analysisEngine->analyze(slice, sampleRate, pitchThresh, rmsThresh, minDur);
}

void MainWindow::exportSelectionCode()
{
    if (!m_pendingSelection.hasSelection) return;
    
    const auto &allNotes = m_analysisEngine->getResults();
    if (allNotes.isEmpty()) return;
    
    QVector<MusicNote> selectedNotes;
    
    double t_start = m_pendingSelection.t_start;
    double t_end = m_pendingSelection.t_end;
    
    for (const auto &note : allNotes) {
        // Check if note overlaps or is contained in selection
        double noteCenter = note.startTime + note.duration / 2.0;
        if (noteCenter >= t_start && noteCenter <= t_end) {
            // Adjust time to be relative to start of selection
            MusicNote n = note;
            n.startTime -= t_start; 
            selectedNotes.append(n);
        }
    }
    
    if (selectedNotes.isEmpty()) {
        QMessageBox::information(this, tr("导出"), tr("选区内没有检测到音符"));
        return;
    }

    QString fileName = QFileDialog::getSaveFileName(this, tr("导出选区 C 代码"), 
        "selection.c", tr("C Source Files (*.c)"));
        
    if (fileName.isEmpty()) return;
    
    QString code = CodeGenerator::generateCFile(selectedNotes, "selection.wav", bpmSpinBox->value());
    
    QFile file(fileName);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&file);
        out << code;
        file.close();
        statusLabel->setText(tr("成功导出选区到 %1").arg(fileName));
        QMessageBox::information(this, tr("导出成功"), tr("选区代码已生成!"));
    } else {
        QMessageBox::critical(this, tr("错误"), tr("无法保存文件!"));
    }
}

void MainWindow::cancelSelection()
{
    m_pendingSelection.hasSelection = false;
    m_waveformView->clearSelection();
    if (isolateAction) isolateAction->setEnabled(false); // Update UI state
    
    // Restore player source to original
    if (!m_currentAudioPath.isEmpty()) {
        m_player->setSource(QUrl::fromLocalFile(m_currentAudioPath));
    }
    
    
    statusLabel->setText(tr("选区已取消"));
}

void MainWindow::stopPlayback()
{
    m_player->stop();
    // Reset to start
    m_player->setPosition(0);
    statusLabel->setText(tr("停止"));
}

void MainWindow::applyQuantization()
{
    if (!bpmSpinBox) return;
    double bpm = bpmSpinBox->value();
    
    statusLabel->setText(tr("正在量化... BPM: %1").arg(bpm));
    m_analysisEngine->quantize(bpm);
    // analysisFinished signal will update UI
    statusLabel->setText(tr("量化完成 (1/16拍网格)"));
}

void MainWindow::onNoteDeleted(int index)
{
    m_analysisEngine->deleteNote(index);
    // Refresh table only? Or just let user keep deleting?
    // NoteTableView needs update.
    m_noteTableView->setNotes(m_analysisEngine->getResults());
    
    statusLabel->setText(tr("已删除音符 #%1").arg(index));
}
