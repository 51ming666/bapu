#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QToolBar>
#include <QAction>
#include <QLabel>
#include <QSpinBox>
#include <QProgressBar>
#include <QToolBar>
#include <QStatusBar>
#include <QDoubleSpinBox> // Feature 2
#include <QComboBox>     // Key/Scale selection

class AudioReader;
class AnalysisEngine;
class WaveformView;
class NoteTableView;
class QMediaPlayer;
class QAudioOutput;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void openFile();
    void exportCode();
    void togglePlayback();
    
    // New slots
    void onAudioLoaded(bool success);

    void onAnalysisFinished();
    void onAudioIsolated(const QString &outputPath);
    void onPythonError(const QString &msg);
    void onSelectionMade(double t_start, double t_end, double f_min, double f_max);
    

    void onWaveformContextMenu(const QPoint &pos);
    
    // UI Helpers
    void playIsolatedAudio();
    void analyzeSelection();
    void exportSelectionCode();
    void cancelSelection();
    void stopPlayback();
    void applyQuantization();
    void onNoteDeleted(int index); // Feature 3 signal handler

private:
    void setupUi();
    void applyStyle();
    void createActions();
    void createMenus();

    // Core Modules
    AudioReader *m_audioReader = nullptr;
    AnalysisEngine *m_analysisEngine = nullptr;
    QMediaPlayer *m_player = nullptr;
    QAudioOutput *m_audioOutput = nullptr;
    
    // UI Modules
    WaveformView *m_waveformView = nullptr;
    NoteTableView *m_noteTableView = nullptr;
    
    void runAnalysis(); // Helper helper

    // Actions
    QAction *openAction = nullptr;
    QAction *exampleAction = nullptr;
    QAction *exportAction = nullptr;
    QAction *playAction = nullptr;
    QAction *stopAction = nullptr; // Reset/Stop
    QAction *isolateAction = nullptr;
    QAction *exportSelAction = nullptr; // Export Selection
    QAction *quantizeAction = nullptr; // Quantize
    
    // Controls
    QSpinBox *bpmSpinBox = nullptr;
    QDoubleSpinBox *thresholdSpinBox = nullptr; // Pitch Sensitivity
    QDoubleSpinBox *rmsSpinBox = nullptr;       // RMS Threshold
    QDoubleSpinBox *durationSpinBox = nullptr;  // Min Duration
    QComboBox *keyComboBox = nullptr;           // Key/Scale Selection
    QAction *reanalyzeAction = nullptr;         // Re-run
    
    // Logic state
    QString m_currentAudioPath;
    struct {
        double t_start = 0;
        double t_end = 0;
        double f_min = 0;
        double f_max = 0;
        bool hasSelection = false;
    } m_pendingSelection;
    
    // UI Elements
    QLabel *statusLabel = nullptr;
    QProgressBar *progressBar = nullptr;
};

#endif // MAINWINDOW_H
