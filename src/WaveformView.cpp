#include "WaveformView.h"
#include <QPainter>
#include <QMouseEvent>
#include <QScrollBar>
#include <QMenu>
#include <QDebug>
#include <QKeyEvent> // Feature 3
#include <QtMath>

WaveformView::WaveformView(QWidget *parent)
    : QAbstractScrollArea(parent)
{
    // Enable mouse tracking if we want hover effects (optional)
    setMouseTracking(true);
    
    // Dark background for the viewport
    viewport()->setStyleSheet("background-color: #1e1e1e;");
}

void WaveformView::setSamples(const QVector<float> &samples, int sampleRate)
{
    m_samples = samples;
    m_sampleRate = sampleRate;
    m_selectionRect = QRect();
    m_notes.clear(); // Clear old notes when new audio loaded
    
    // Reset geometry
    updateScrollBars();
    viewport()->update();
}

void WaveformView::setNotes(const QVector<MusicNote> &notes)
{
    m_notes = notes;
    viewport()->update();
}



void WaveformView::setCursorPosition(double seconds)
{
    if (qAbs(m_cursorPosition - seconds) > 0.001) {
        m_cursorPosition = seconds;
        
        // Auto-scroll if cursor is out of view
        int pixelsPerSecond = 100;
        int x = m_cursorPosition * pixelsPerSecond;
        int viewportWidth = viewport()->width();
        int scrollX = horizontalScrollBar()->value();
        
        if (x < scrollX || x > scrollX + viewportWidth) {
            horizontalScrollBar()->setValue(x - viewportWidth / 2);
        }
        
        viewport()->update();
    }
}

void WaveformView::clear()
{
    qDebug() << "DEBUG: WaveformView::clear()";
    m_samples.clear();
    update();
}

void WaveformView::resizeEvent(QResizeEvent *event)
{
    updateScrollBars();
    QAbstractScrollArea::resizeEvent(event);
}

void WaveformView::paintEvent(QPaintEvent *event)
{
    QPainter painter(viewport());
    int scrollX = horizontalScrollBar()->value();
    painter.translate(-scrollX, 0); // Fix scrolling render
    
    // Background
    // paint background rect needs to cover visible area? Viewport auto-fills background?
    // We set stylesheet, so ok. // Crisp lines usually better for waveform
    
    // Fill Background
    painter.fillRect(viewport()->rect(), QColor("#1e1e1e")); 

    // Draw
    drawWaveform(painter);
    drawNotes(painter);
    
    // Draw Selection
    if (m_selectionRect.isValid() && m_selectionRect.width() > 0) {
        // Selection is stored in Pixel Coordinates (Absolute)
        painter.fillRect(m_selectionRect, QColor(255, 255, 0, 40)); // Yellow, low opacity
        painter.setPen(QColor(255, 255, 0, 150));
        painter.drawRect(m_selectionRect);
    }
    
    // Draw Cursor
    if (m_samples.size() > 0) {
        int cursorX = m_cursorPosition * m_pixelsPerSecond;
        painter.setPen(QPen(Qt::red, 1));
        painter.drawLine(cursorX, 0, cursorX, height());
    }
    // Draw Grid / Time Ruler (Optional, maybe later)
}

void WaveformView::drawWaveform(QPainter &painter)
{
    if (m_samples.isEmpty()) return;

    int scrollX = horizontalScrollBar()->value();
    
    // Calculate visible time range
    int startX = scrollX;
    int endX = scrollX + viewport()->width();
    
    // Don't draw beyond audio length
    double totalSeconds = (double)m_samples.size() / m_sampleRate;
    int totalWidth = totalSeconds * m_pixelsPerSecond;
    
    if (startX > totalWidth) return;
    if (endX > totalWidth) endX = totalWidth;

    int height = viewport()->height();
    double centerY = height / 2.0;
    double scaleY = height / 2.0 * 0.9; // 90% height
    
    int samplesPerPixel = m_sampleRate / m_pixelsPerSecond;
    if (samplesPerPixel < 1) samplesPerPixel = 1;

    // Ocenaudio Style:
    // Solid fill for min/max
    painter.setPen(QPen(QColor("#00e5ff"), 1)); 
    painter.setBrush(Qt::NoBrush);

    // Using Lines for performance
    // For each pixel column
    for (int x = startX; x < endX; ++x) {
        int sampleIdx = (double)x / m_pixelsPerSecond * m_sampleRate;
        if (sampleIdx >= m_samples.size()) break;

        float minVal = 0; 
        float maxVal = 0;
        
        // Scan subsample
        int endIdx = sampleIdx + samplesPerPixel;
        if (endIdx > m_samples.size()) endIdx = m_samples.size();
        
        if (sampleIdx < endIdx) {
            minVal = m_samples[sampleIdx];
            maxVal = m_samples[sampleIdx];
            for(int i=sampleIdx+1; i<endIdx; ++i) {
                float v = m_samples[i];
                if(v < minVal) minVal = v;
                if(v > maxVal) maxVal = v;
            }
        }
        
        double yMin = centerY - (maxVal * scaleY);
        double yMax = centerY - (minVal * scaleY);
        
        // Draw vertical line for this pixel
        if (qAbs(yMax - yMin) < 1.0) {
            painter.drawPoint(x, centerY); // Silence
        } else {
            painter.drawLine(x, yMin, x, yMax);
        }
    }
}

void WaveformView::drawNotes(QPainter &painter)
{
    if (m_notes.isEmpty()) return;

    int viewportH = viewport()->height();
    
    int i = 0; // Index tracker
    
    // Pitch Range Mapping: C2 (MIDI 36) to C6 (MIDI 84)
    // You can adjust this range or make it dynamic
    double minMidi = 36.0;
    double maxMidi = 84.0;
    
    painter.setPen(QPen(Qt::white, 1));
    painter.setFont(QFont("Arial", 8));

    for (const auto &note : m_notes) {
        // Calculate X
        int x = note.startTime * m_pixelsPerSecond;
        int w = note.duration * m_pixelsPerSecond;
        if (w < 2) w = 2; // Min width

        // Optimization: Skip if out of view
        // Note: painter has translation applied (-scrollX)
        // We can just draw, Qt clips. But for huge count, manual clip is better.
        // Let's rely on simple clipping for now (count is usually low < 1000)

        // Calculate Y based on frequency
        double midi = 69 + 12 * qLn(note.frequency / 440.0) / qLn(2.0);
        
        // Map MIDI to 0-1 (0=Bottom, 1=Top)
        // In Qt coords, 0 is Top. So we mistakenly said 0=Bottom in thought.
        // We want High Pitch -> Top (Small Y)
        
        double normalized = (midi - minMidi) / (maxMidi - minMidi);
        // Clamp
        if (normalized < 0) normalized = 0;
        if (normalized > 1) normalized = 1;

        // Invert for Y (1 = Top = 0px)
        // actually 1.0 normalized (High Pitch) -> 0.1 * H (Top with margin)
        // 0.0 normalized (Low Pitch) -> 0.9 * H (Bottom with margin)
        
        double yPos = (1.0 - normalized) * (viewportH * 0.8) + (viewportH * 0.1);
        int h = 16; // Block height
        
        QRect rect(x, yPos - h/2, w, h);
        
        // Draw
        if (i == m_selectedNoteIndex) {
            painter.fillRect(rect, QColor(255, 100, 100, 180)); // Red highlight
            painter.setPen(QPen(Qt::white, 2));
        } else {
            painter.fillRect(rect, QColor(0, 255, 255, 100)); // Cyan
            painter.setPen(QPen(Qt::white, 1));
        }
        
        painter.drawRect(rect);
        
        // Text
        if (w > 20) {
            painter.drawText(rect, Qt::AlignCenter, note.noteName);
        }
        
        i++;
    }
}

void WaveformView::updateScrollBars()
{
    double totalWidth = 0;
    if (m_sampleRate > 0)
        totalWidth = ((double)m_samples.size() / m_sampleRate) * m_pixelsPerSecond;
    
    // Set ScrollBar Range
    horizontalScrollBar()->setRange(0, totalWidth - viewport()->width());
    horizontalScrollBar()->setPageStep(viewport()->width());
}

void WaveformView::mousePressEvent(QMouseEvent *event)
{
    // Feature: Allow Right Click Selection
    if (event->button() == Qt::LeftButton || event->button() == Qt::RightButton) {
        int scrollX = horizontalScrollBar()->value();
        int mouseX = event->pos().x() + scrollX;
        
        // Start selection (Store pixel coordinates)
        m_isSelecting = true;
        m_selectionStart = QPoint(mouseX, 0); 
        m_selectionRect = QRect(mouseX, 0, 0, viewport()->height());
        
        // Only seek on Left Click
        if (event->button() == Qt::LeftButton) {
            double seconds = (double)mouseX / m_pixelsPerSecond;
            emit seekRequested(seconds);
        }
        
        viewport()->update();
    }
}

void WaveformView::mouseMoveEvent(QMouseEvent *event)
{
    int scrollX = horizontalScrollBar()->value();
    int mouseX = event->pos().x() + scrollX;
    
    if (m_isSelecting) {
        // Update Selection Rect
        int startX = m_selectionStart.x();
        int width = mouseX - startX;
        
        m_selectionRect = QRect(startX, 0, width, viewport()->height()).normalized();
        viewport()->update();
    }
    
    // Auto-scroll if dragging at edges? (Optional optimization)
}

void WaveformView::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_isSelecting) {
        m_isSelecting = false;
        
        if (m_selectionRect.width() > 5) {
             // Valid selection made
             double t_start = (double)m_selectionRect.left() / m_pixelsPerSecond;
             double t_end = (double)m_selectionRect.right() / m_pixelsPerSecond;
             
             // Full freq range for now
             double f_min = 0;
             double f_max = m_sampleRate / 2.0;

             emit selectionMade(t_start, t_end, f_min, f_max);
        } else {
             // Clicked (clear selection)
             m_selectionRect = QRect();
             emit selectionMade(0, 0, 0, 0); // Or signal clear
        }
        viewport()->update();
    }
}

void WaveformView::wheelEvent(QWheelEvent *event)
{
    if (event->modifiers() & Qt::ControlModifier) {
        // Zoom
        double angle = event->angleDelta().y();
        double factor = (angle > 0) ? 1.1 : 0.9;
        
        m_pixelsPerSecond *= factor;
        
        // Clamp zoom
        if (m_pixelsPerSecond < 10.0) m_pixelsPerSecond = 10.0;
        if (m_pixelsPerSecond > 2000.0) m_pixelsPerSecond = 2000.0;
        
        updateScrollBars();
        viewport()->update();
        event->accept();
    } else {
        QAbstractScrollArea::wheelEvent(event);
    }
}

void WaveformView::contextMenuEvent(QContextMenuEvent *event)
{
    if (m_isSelecting) return; 
    emit contextMenuRequested(event->globalPos());
}

void WaveformView::clearSelection()
{
    m_selectionRect = QRect();
    m_isSelecting = false;
    viewport()->update();
}

void WaveformView::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace) {
        if (m_selectedNoteIndex >= 0 && m_selectedNoteIndex < m_notes.size()) {
            int index = m_selectedNoteIndex;
            m_notes.removeAt(index);
            m_selectedNoteIndex = -1;
            
            emit noteDeleted(index);
            viewport()->update();
        }
    } else {
        QAbstractScrollArea::keyPressEvent(event);
    }
}
