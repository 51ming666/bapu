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
    resize(1200, 800);
    setWindowTitle(tr("Bapu - 嵌入式音频扒谱助手"));

    createActions();
    createMenus();

    // Central Widget Setup
    QWidget *centralWidget = new QWidget(this);
    centralWidget->setObjectName("CentralWidget");
    QVBoxLayout *mainLayout = new QVBoxLayout(centralWidget);
    mainLayout->setContentsMargins(10, 10, 10, 10);
    mainLayout->setSpacing(10);
    
    QSplitter *splitter = new QSplitter(Qt::Vertical, centralWidget);
    splitter->setHandleWidth(2);
    
    // Waveform View Container
    QWidget *waveContainer = new QWidget(splitter);
    QVBoxLayout *waveLayout = new QVBoxLayout(waveContainer);
    waveLayout->setContentsMargins(0, 0, 0, 0);
    QLabel *waveLabel = new QLabel(tr("音频波形"), waveContainer);
    waveLabel->setStyleSheet("font-weight: bold; color: #aaa; margin-bottom: 5px;");
    waveLayout->addWidget(waveLabel);
    
    m_waveformView = new WaveformView(splitter);
    m_waveformView->setMinimumHeight(200);
    splitter->addWidget(m_waveformView);



    // Old connection removed, moved to setup
    /*
    connect(m_waveformView, &WaveformView::seekRequested, [this](double seconds) {
        if (m_player) {
            m_player->setPosition(static_cast<qint64>(seconds * 1000));
        }
    });
    */
    
    // Note Table View Container
    QWidget *tableContainer = new QWidget(splitter);
    QVBoxLayout *tableLayout = new QVBoxLayout(tableContainer);
    tableLayout->setContentsMargins(0, 0, 0, 0);
    QLabel *tableLabel = new QLabel(tr("识别结果 (双击可修改)"), tableContainer);
    tableLabel->setStyleSheet("font-weight: bold; color: #aaa; margin-bottom: 5px;");
    tableLayout->addWidget(tableLabel);

    m_noteTableView = new NoteTableView(tableContainer);
    tableLayout->addWidget(m_noteTableView);
    
    splitter->addWidget(tableContainer);

    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 2);

    mainLayout->addWidget(splitter);
    setCentralWidget(centralWidget);

    // Status Bar
    statusLabel = new QLabel(tr("就绪"));
    statusLabel->setStyleSheet("color: #888;");
    statusBar()->addWidget(statusLabel);
}

void MainWindow::applyStyle()
{
    // Modern Dark Theme
// Modern VS Code-like Dark Theme
    QString qss = R"(
        QMainWindow {
            background-color: #1e1e1e;
        }
        QWidget {
            color: #cccccc;
            font-family: "Segoe UI", "Microsoft YaHei", sans-serif;
            font-size: 13px;
        }
        
        /* --- ToolBar --- */
        QToolBar {
            background-color: #252526;
            border-bottom: 1px solid #2d2d2d;
            padding: 6px;
            spacing: 8px; /* More space between items */
        }
        QToolButton {
            background-color: transparent;
            border: 1px solid transparent;
            border-radius: 4px;
            padding: 6px;
        }
        QToolButton:hover {
            background-color: #3e3e42;
        }
        QToolButton:pressed {
            background-color: #007acc;
            color: white;
        }
        
        /* --- Inputs (SpinBox, DoubleSpinBox) --- */
        QSpinBox, QDoubleSpinBox {
            background-color: #3c3c3c;
            border: 1px solid #3c3c3c;
            border-radius: 4px;
            padding: 4px 8px;
            color: #cccccc;
        }
        QSpinBox:focus, QDoubleSpinBox:focus {
            border: 1px solid #007acc;
        }
        QSpinBox::up-button, QSpinBox::down-button,
        QDoubleSpinBox::up-button, QDoubleSpinBox::down-button {
            border: none;
            background: transparent;
            width: 16px;
        }
        QSpinBox::up-button:hover, QSpinBox::down-button:hover {
            background-color: #4e4e52;
        }
        
        /* --- Labels --- */
        QLabel {
            color: #bbbbbb;
            font-weight: normal;
        }
        
        /* --- Buttons --- */
        QPushButton {
            background-color: #0e639c;
            color: white;
            border: none;
            border-radius: 4px;
            padding: 6px 16px;
            font-weight: 500;
        }
        QPushButton:hover {
            background-color: #1177bb;
        }
        QPushButton:pressed {
            background-color: #0d5789;
        }
        
        /* --- Table View --- */
        QTableWidget {
            background-color: #1e1e1e;
            gridline-color: transparent; /* Remove grid lines */
            border: none;
            selection-background-color: #094771;
            selection-color: white;
            alternate-background-color: #252526; /* Zebra stripe */
            outline: none;
        }
        QTableWidget::item {
            padding: 4px;
            border-bottom: 1px solid #2d2d2d; /* Subtle row separator */
        }
        QTableWidget::item:selected {
            background-color: #37373d;
            border: none;
        }
        QHeaderView::section {
            background-color: #252526;
            color: #cccccc;
            padding: 6px 10px;
            border: none;
            border-bottom: 1px solid #3e3e42;
            font-weight: bold;
        }
        
        /* --- ScrollBars --- */
        QScrollBar:vertical {
            border: none;
            background: #1e1e1e;
            width: 12px;
            margin: 0px;
        }
        QScrollBar::handle:vertical {
            background: #424242;
            min-height: 20px;
            border-radius: 6px;
            margin: 2px;
        }
        QScrollBar::handle:vertical:hover {
            background: #4f4f4f;
        }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
            height: 0px;
        }
        QScrollBar:horizontal {
            border: none;
            background: #1e1e1e;
            height: 12px;
            margin: 0px;
        }
        QScrollBar::handle:horizontal {
            background: #424242;
            min-width: 20px;
            border-radius: 6px;
            margin: 2px;
        }
        
        /* --- Status Bar --- */
        QStatusBar {
            background-color: #007acc;
            color: white;
        }
        QProgressBar {
            border: 1px solid #3e3e42;
            border-radius: 3px;
            text-align: center;
            background-color: #252526;
        }
        QProgressBar::chunk {
            background-color: #007acc;
            width: 1px;
        }
    )";
    qApp->setStyleSheet(qss);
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
    QMenu *fileMenu = menuBar()->addMenu(tr("文件 (&F)"));
    fileMenu->addAction(openAction);
    fileMenu->addAction(exampleAction);
    fileMenu->addAction(exportAction);
    fileMenu->addSeparator();
    fileMenu->addAction(tr("退出 (&X)"), this, &QWidget::close);

    // --- Toolbar ---
    QToolBar *toolbar = addToolBar("Main Toolbar");
    toolbar->setMovable(false);
    toolbar->setIconSize(QSize(20, 20)); // Smaller icons
    
    toolbar->addAction(openAction);
    toolbar->addAction(exampleAction);
    toolbar->addSeparator();
    
    // Threshold Control
    toolbar->addWidget(new QLabel(tr(" 灵敏度:")));
    thresholdSpinBox = new QDoubleSpinBox(this);
    thresholdSpinBox->setRange(0.01, 0.5);
    thresholdSpinBox->setSingleStep(0.01);
    thresholdSpinBox->setValue(0.15);
    thresholdSpinBox->setToolTip(tr("音高检测阈值 (越小越敏感)"));
    thresholdSpinBox->setFixedWidth(60);
    toolbar->addWidget(thresholdSpinBox);
    
    // RMS Control
    rmsSpinBox = new QDoubleSpinBox(this);
    toolbar->addWidget(new QLabel(tr(" 最小响度:")));
    rmsSpinBox->setRange(0.001, 0.1);
    rmsSpinBox->setSingleStep(0.001);
    rmsSpinBox->setDecimals(3);
    rmsSpinBox->setValue(0.005);
    rmsSpinBox->setToolTip(tr("RMS 能量阈值 (排除噪音)"));
    rmsSpinBox->setFixedWidth(70);
    toolbar->addWidget(rmsSpinBox);

    // Duration Control
    durationSpinBox = new QDoubleSpinBox(this);
    toolbar->addWidget(new QLabel(tr(" 最短时长(s):")));
    durationSpinBox->setRange(0.01, 0.5);
    durationSpinBox->setSingleStep(0.01);
    durationSpinBox->setValue(0.08);
    durationSpinBox->setToolTip(tr("音符最短持续时间 (秒)"));
    durationSpinBox->setFixedWidth(60);
    toolbar->addWidget(durationSpinBox);
    
    // Re-analyze Button
    QAction *refreshAct = new QAction(style()->standardIcon(QStyle::SP_BrowserReload), tr("重新识别"), this);
    connect(refreshAct, &QAction::triggered, this, &MainWindow::runAnalysis);
    toolbar->addAction(refreshAct);

    toolbar->addSeparator();
    toolbar->addAction(playAction);
    toolbar->addAction(stopAction);
    toolbar->addSeparator();
    
    // BPM Control
    toolbar->addWidget(new QLabel(tr(" BPM:")));
    bpmSpinBox = new QSpinBox(this);
    bpmSpinBox->setRange(40, 240);
    bpmSpinBox->setValue(120);
    toolbar->addWidget(bpmSpinBox);
    toolbar->addAction(quantizeAction);
    
    // Actions
    toolbar->addSeparator();
    toolbar->addAction(exportAction);
    toolbar->addAction(exportSelAction);
    toolbar->addAction(isolateAction);
    
    // --- Status Bar ---
    statusLabel = new QLabel(tr("Ready."));
    progressBar = new QProgressBar();
    progressBar->setRange(0, 100);
    progressBar->setValue(0);
    progressBar->setFixedWidth(150);
    progressBar->setVisible(false); // Hide initially
    
    statusBar()->addWidget(statusLabel, 1); // Expand label
    statusBar()->addWidget(progressBar);    // Fixed width bar

    // --- Connect Analysis Progress ---
    connect(m_analysisEngine, &AnalysisEngine::progressChanged, this, [this](int percent){
        progressBar->setVisible(true);
        progressBar->setValue(percent);
    });
    
    // Finish signal logic handles hiding it too? Or just stays 100% until next run.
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
