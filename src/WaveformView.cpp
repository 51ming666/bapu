#include "WaveformView.h"
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QScrollBar>
#include <QMenu>
#include <QDebug>
#include <QKeyEvent> // Feature 3
#include <QtMath>
#include <QTimer>
#include <QElapsedTimer>

WaveformView::WaveformView(QWidget *parent)
    : QAbstractScrollArea(parent)
{
    // Enable mouse tracking if we want hover effects (optional)
    setMouseTracking(true);
    
    // Dark background for the viewport
    viewport()->setStyleSheet("background-color: #1e1e1e;");

    // Inertia Init
    m_isDragging = false;
    m_scrollVelocity = 0;
    m_inertiaTimer = new QTimer(this);
    m_inertiaTimer->setInterval(16); // ~60 FPS
    connect(m_inertiaTimer, &QTimer::timeout, [this]() {
        if (qAbs(m_scrollVelocity) < 1.0) {
            m_inertiaTimer->stop();
            m_scrollVelocity = 0;
            return;
        }
        
        // Decay
        m_scrollVelocity *= 0.95; // Friction
        
        // Apply
        int currentX = horizontalScrollBar()->value();
        horizontalScrollBar()->setValue(currentX - (int)m_scrollVelocity);
        viewport()->update();
    });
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
    painter.setRenderHint(QPainter::Antialiasing); // Enable AA

    int scrollX = horizontalScrollBar()->value();
    painter.translate(-scrollX, 0); 
    
    // Background (Deep Obsidian Gradient)
    QLinearGradient bgGrad(0, 0, 0, viewport()->height());
    bgGrad.setColorAt(0.0, QColor("#0F0F13"));
    bgGrad.setColorAt(1.0, QColor("#18181B"));
    painter.fillRect(viewport()->rect().translated(scrollX, 0), bgGrad); 

    // Draw
    drawWaveform(painter);
    drawNotes(painter);
    
    // Draw Selection
    if (m_selectionRect.isValid() && m_selectionRect.width() > 0) {
        painter.setPen(QPen(QColor("#06B6D4"), 1)); // Cyan 500
        painter.setBrush(QColor(6, 182, 212, 40));  // Cyan with low opacity
        painter.drawRect(m_selectionRect);
        
        // Add "handles" visual
        painter.fillRect(m_selectionRect.left(), 0, 1, height(), QColor("#22D3EE"));
        painter.fillRect(m_selectionRect.right(), 0, 1, height(), QColor("#22D3EE"));
    }
    
    // Draw Cursor
    if (m_samples.size() > 0) {
        int cursorX = m_cursorPosition * m_pixelsPerSecond;
        painter.setPen(QPen(QColor("#EC4899"), 2)); // Pink 500 cursor
        painter.drawLine(cursorX, 0, cursorX, height());
        
        // Cursor Head
        QPolygon head;
        head << QPoint(cursorX, 0) << QPoint(cursorX-5, 0) << QPoint(cursorX, 8) << QPoint(cursorX+5, 0);
        painter.setBrush(QColor("#EC4899"));
        painter.setPen(Qt::NoPen);
        painter.drawPolygon(head);
    }
}

void WaveformView::drawWaveform(QPainter &painter)
{
    if (m_samples.isEmpty()) return;

    int scrollX = horizontalScrollBar()->value();
    int startX = scrollX;
    int endX = scrollX + viewport()->width();
    
    double totalSeconds = (double)m_samples.size() / m_sampleRate;
    int totalWidth = totalSeconds * m_pixelsPerSecond;
    
    if (startX > totalWidth) return;
    if (endX > totalWidth) endX = totalWidth;

    int height = viewport()->height();
    double centerY = height / 2.0;
    // slightly reduced scale to avoid clipping max
    double scaleY = height / 2.0 * 0.95; 
    
    int samplesPerPixel = m_sampleRate / m_pixelsPerSecond;
    if (samplesPerPixel < 1) samplesPerPixel = 1;

    // Use QPainterPath for smooth feel
    QPainterPath pathTop;
    QPainterPath pathBottom;
    
    // Optimization to reduce points (Draw 1 point per pixel)
    pathTop.moveTo(startX, centerY);
    pathBottom.moveTo(startX, centerY);

    for (int x = startX; x < endX; ++x) {
        int sampleIdx = (double)x / m_pixelsPerSecond * m_sampleRate;
        if (sampleIdx >= m_samples.size()) break;

        float minVal = m_samples[sampleIdx];
        float maxVal = m_samples[sampleIdx];
        
        int nextIdx = sampleIdx + samplesPerPixel;
        if (nextIdx > m_samples.size()) nextIdx = m_samples.size();
        
        for(int i = sampleIdx + 1; i < nextIdx; ++i) {
            float v = m_samples[i];
            if(v < minVal) minVal = v;
            if(v > maxVal) maxVal = v;
        }
        
        double yTop = centerY - (maxVal * scaleY);
        double yBottom = centerY - (minVal * scaleY);

        pathTop.lineTo(x, yTop);
        pathBottom.lineTo(x, yBottom);
    }

    // Close paths
    pathTop.lineTo(endX, centerY);
    pathBottom.lineTo(endX, centerY);
    
    // 1. Draw Fill (Gradient)
    QLinearGradient fillGrad(0, 0, 0, height);
    fillGrad.setColorAt(0.5, QColor(99, 102, 241, 120)); // Indigo 500 (Center)
    fillGrad.setColorAt(0.0, QColor(99, 102, 241, 0));   // Transparent top
    fillGrad.setColorAt(1.0, QColor(99, 102, 241, 0));   // Transparent bottom
    
    // Combine for fill
    QPainterPath fillPath = pathTop;
    fillPath.connectPath(pathBottom.toReversed());
    
    painter.setPen(Qt::NoPen);
    painter.setBrush(fillGrad);
    painter.drawPath(fillPath);
    
    // 2. Draw Stroke (Top/Bottom edges)
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor("#818CF8"), 1)); // Indigo 400
    painter.drawPath(pathTop);
    painter.drawPath(pathBottom);
}

void WaveformView::drawNotes(QPainter &painter)
{
    if (m_notes.isEmpty()) return;

    int viewportH = viewport()->height();
    
        // Pitch Range: C2 (36) - C6 (84)
    double minMidi = 36.0;
    double maxMidi = 84.0;
    
    for (int i = 0; i < m_notes.size(); ++i) {
        const auto &note = m_notes[i];
        
        int x = note.startTime * m_pixelsPerSecond;
        int w = note.duration * m_pixelsPerSecond;
        if (w < 4) w = 4; // Min width for visibility

        // Skip invisible
        int scrollX = horizontalScrollBar()->value();
        if (x + w < scrollX || x > scrollX + viewport()->width()) continue;

        double midi = 69 + 12 * qLn(note.frequency / 440.0) / qLn(2.0);
        double normalized = (midi - minMidi) / (maxMidi - minMidi);
        if (normalized < 0) normalized = 0;
        if (normalized > 1) normalized = 1;

        double yPos = (1.0 - normalized) * (viewportH * 0.8) + (viewportH * 0.1);
        int h = 20; // Slightly thicker for modern look
        
        QRectF rect(x, yPos - h/2.0, w, h);
        
        // Gradient for Note (UI UX Pro Max Colors)
        QLinearGradient noteGrad(rect.topLeft(), rect.bottomRight());
        
        if (i == m_selectedNoteIndex) {
            // Selected: Vibrant Pink -> Purple
            noteGrad.setColorAt(0, QColor("#F472B6")); // Pink 400
            noteGrad.setColorAt(1, QColor("#C084FC")); // Purple 400
            painter.setPen(QPen(QColor("#ffffff"), 2)); // Thicker white border
        } else {
            // Normal: Cyan -> Indigo
            noteGrad.setColorAt(0, QColor("#22D3EE")); // Cyan 400
            noteGrad.setColorAt(1, QColor("#6366F1")); // Indigo 500
            painter.setPen(Qt::NoPen);
        }
        
        // Shadow (Simulated via offset rect, faster than shadow effect)
        painter.setBrush(QColor(0, 0, 0, 100));
        painter.drawRoundedRect(rect.translated(2, 2), 4, 4);

        painter.setBrush(noteGrad);
        painter.drawRoundedRect(rect, 4, 4);
        
        // Draw Note Name
        painter.setPen(Qt::white);
        painter.drawText(rect, Qt::AlignCenter, note.noteName);
    }
}

void WaveformView::drawTimeRuler(QPainter &painter)
{
    // RULER HEIGHT = 20px at bottom
    int viewportH = viewport()->height();
    int rulerH = 20;
    int yTop = viewportH - rulerH;
    
    // Background for ruler
    painter.fillRect(horizontalScrollBar()->value(), yTop, viewport()->width(), rulerH, QColor(0, 0, 0, 100));
    painter.setPen(QPen(QColor(255, 255, 255, 150), 1));
    painter.drawLine(horizontalScrollBar()->value(), yTop, horizontalScrollBar()->value() + viewport()->width(), yTop);

    // Visible range
    int scrollX = horizontalScrollBar()->value();
    int viewportW = viewport()->width();
    double startSec = (double)scrollX / m_pixelsPerSecond;
    double endSec = (double)(scrollX + viewportW) / m_pixelsPerSecond;

    // Grid step calculation (Adaptive)
    double step = 1.0; 
    if (m_pixelsPerSecond > 200) step = 0.5;
    if (m_pixelsPerSecond > 500) step = 0.1;
    if (m_pixelsPerSecond < 50) step = 5.0;

    // Align start
    double currentSec = floor(startSec / step) * step;

    painter.setFont(QFont("Arial", 9));
    
    while (currentSec < endSec) {
        int x = currentSec * m_pixelsPerSecond;
        
        // Tick mark
        int tickH = 5;
        if (fmod(currentSec, 1.0) < 0.001) tickH = 10; // 1 second mark thicker
        
        painter.setPen(QColor(255, 255, 255, 180));
        painter.drawLine(x, viewportH - tickH, x, viewportH);
        
        // Text Label (only for main seconds or if zoomed enough)
        if (tickH == 10 || m_pixelsPerSecond > 150) {
            QString timeText = QString::number(currentSec, 'f', (step < 1.0) ? 1 : 0);
            // Append 's' for clarity? No, just numbers like typical DAWs
            painter.drawText(x + 2, viewportH - 2, timeText);
        }

        currentSec += step;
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
    // Stop any existing inertia
    m_inertiaTimer->stop();
    m_scrollVelocity = 0;

    // Feature: Allow Right Click Selection
    if (event->button() == Qt::LeftButton || event->button() == Qt::RightButton) {
        int scrollX = horizontalScrollBar()->value();
        int mouseX = event->pos().x() + scrollX;
        
        // Check if Middle Mouse button (or Alt+Left) for Panning/Scrolling?
        // Let's assume Right Click is select, Left Click is Seek.
        // But for Physics Scrolling, usually it's "Grab and Drag" (Hand Tool).
        // Let's use Middle Button OR Alt+Left for dragging.
        
        bool isHandTool = (event->buttons() & Qt::MiddleButton) || (event->modifiers() & Qt::AltModifier);
        
        if (isHandTool) {
            m_isDragging = true;
            m_lastDragPos = event->pos();
            m_dragTimer.restart();
            setCursor(Qt::ClosedHandCursor);
        } else {
             // Selection / Seek Logic
             m_isSelecting = true;
             m_selectionStart = QPoint(mouseX, 0); 
             m_selectionRect = QRect(mouseX, 0, 0, viewport()->height());
             
             // Only seek on Left Click (Immediate jump)
             if (event->button() == Qt::LeftButton) {
                double seconds = (double)mouseX / m_pixelsPerSecond;
                emit seekRequested(seconds);
             }
        }
        
        viewport()->update();
    }
}

void WaveformView::mouseMoveEvent(QMouseEvent *event)
{
    int scrollX = horizontalScrollBar()->value();
    int mouseX = event->pos().x() + scrollX;
    
    if (m_isDragging) {
        QPoint delta = event->pos() - m_lastDragPos;
        m_lastDragPos = event->pos();
        
        // Scroll
        horizontalScrollBar()->setValue(scrollX - delta.x());
        
        // Calculate Velocity (Pixels per interval)
        // Simple instant velocity
        m_scrollVelocity = delta.x(); 
        
    } else if (m_isSelecting) {
        // Update Selection Rect
        int startX = m_selectionStart.x();
        int width = mouseX - startX;
        m_selectionRect = QRect(startX, 0, width, viewport()->height()).normalized();
        viewport()->update();
    }
}

void WaveformView::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_isDragging) {
        m_isDragging = false;
        setCursor(Qt::ArrowCursor);
        
        // Start Inertia if velocity is high enough
        if (qAbs(m_scrollVelocity) > 2.0) {
            m_inertiaTimer->start();
        }
    } else if (m_isSelecting) {
        m_isSelecting = false;
        if (m_selectionRect.width() > 5) {
             double t_start = (double)m_selectionRect.left() / m_pixelsPerSecond;
             double t_end = (double)m_selectionRect.right() / m_pixelsPerSecond;
             double f_min = 0;
             double f_max = m_sampleRate / 2.0;
             emit selectionMade(t_start, t_end, f_min, f_max);
        } else {
             m_selectionRect = QRect();
             emit selectionMade(0, 0, 0, 0); 
        }
        viewport()->update();
    }
}

void WaveformView::wheelEvent(QWheelEvent *event)
{
    if (event->modifiers() & Qt::ControlModifier) {
        // ═══════════════════════════════════════════════════════════════
        //  Mouse-Centered Zoom (Steve Jobs Directive: Physics)
        // ═══════════════════════════════════════════════════════════════
        
        // 1. Calculate time under mouse BEFORE zoom
        int scrollX = horizontalScrollBar()->value();
        int mouseX = event->position().x(); // Local viewport coordinate
        double mouseTime = (double)(scrollX + mouseX) / m_pixelsPerSecond;

        // 2. Apply Zoom Factor
        double angle = event->angleDelta().y();
        double factor = (angle > 0) ? 1.15 : 0.85; // Slightly faster zoom
        
        double newPixelsPerSecond = m_pixelsPerSecond * factor;
        
        // Clamp zoom limits
        if (newPixelsPerSecond < 10.0) newPixelsPerSecond = 10.0;
        if (newPixelsPerSecond > 3000.0) newPixelsPerSecond = 3000.0;
        
        // 3. Apply changes if actual zoom changed
        if (qAbs(newPixelsPerSecond - m_pixelsPerSecond) > 0.001) {
            m_pixelsPerSecond = newPixelsPerSecond;
            updateScrollBars(); // Recalculate ranges based on new scale
            
            // 4. Adjust Scrollbar to keep mouseTime under the same mouseX
            // Equation: (newScrollX + mouseX) / newScale = mouseTime
            // => newScrollX = mouseTime * newScale - mouseX
            int newScrollX = qRound(mouseTime * m_pixelsPerSecond - mouseX);
            horizontalScrollBar()->setValue(newScrollX);
            
            viewport()->update();
        }
        
        event->accept();
    } else {
        // Standard Vertical Scrolling -> Convert to Horizontal for timeline?
        // Or keep vertical if we had multiple tracks. For single track, 
        // usually wheel scrolls horizontally or just does nothing.
        // Let's make simple wheel scroll horizontal for better UX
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
