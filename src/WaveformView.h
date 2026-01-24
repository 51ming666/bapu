#ifndef WAVEFORMVIEW_H
#define WAVEFORMVIEW_H

#include <QAbstractScrollArea>
#include <QVector>
#include <QPixmap>
#include <QImage>
#include <QElapsedTimer> // Needed for m_dragTimer
#include "MusicData.h"

class WaveformView : public QAbstractScrollArea
{
    Q_OBJECT
public:
    explicit WaveformView(QWidget *parent = nullptr);

    void setSamples(const QVector<float> &samples, int sampleRate);
    void setNotes(const QVector<MusicNote> &notes);
    void setCursorPosition(double seconds);
    void setSelectionMode(bool enabled) { m_selectionMode = enabled; }
    
    // Returns selection in Time (seconds) and Frequency (Hz currently ignored here but kept for API compat)
    // Actually we handle logic internal signals, this is just getter
    void clear();
    void clearSelection();

signals:
    void seekRequested(double seconds);

    void selectionMade(double t_start, double t_end, double f_min, double f_max);
    void contextMenuRequested(const QPoint &pos);
    void noteDeleted(int index); // Feature 3

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void wheelEvent(QWheelEvent *event) override; // Zoom support
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override; // Delete support

private:
    void drawWaveform(QPainter &painter);
    void drawNotes(QPainter &painter);
    void drawGrid(QPainter &painter); 
    void drawTimeRuler(QPainter &painter); // New Ruler
    void updateScrollBars();

    // Data
    QVector<float> m_samples;
    QVector<MusicNote> m_notes;
    int m_sampleRate = 44100;
    double m_pixelsPerSecond = 100.0; // Zoom level
    double m_cursorPosition = 0; // seconds
    
    // Selection
    bool m_selectionMode = true; 
    bool m_isSelecting = false;
    QPoint m_selectionStart; // Pixel coordinates
    QRect m_selectionRect;   // Pixel coordinates
    int m_selectedNoteIndex = -1; // Manual Edit
    
    // Inertia Scrolling Members
    QPoint m_lastDragPos;
    double m_scrollVelocity = 0;
    QTimer *m_inertiaTimer = nullptr;
    bool m_isDragging = false;
    QElapsedTimer m_dragTimer;
    
    // Cached / Optimization
    // Pre-calculated min/max pairs for current zoom level could be here
    // But for now we calculate in paintEvent (it's fast enough for simple waveform)
};

#endif // WAVEFORMVIEW_H
