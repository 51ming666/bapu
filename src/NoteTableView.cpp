#include "NoteTableView.h"
#include <QHeaderView>

NoteTableView::NoteTableView(QWidget *parent)
    : QTableWidget(parent)
{
    setColumnCount(4);
    QStringList headers;
    headers << "开始时间 (s)" << "持续时长 (s)" << "频率 (Hz)" << "宏名称";
    setHorizontalHeaderLabels(headers);
    
    horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    setSelectionBehavior(QAbstractItemView::SelectRows);
    setEditTriggers(QAbstractItemView::DoubleClicked); // Allow editing
}

void NoteTableView::setNotes(const QVector<MusicNote> &notes)
{
    clearNotes();
    setRowCount(notes.size());

    for (int i = 0; i < notes.size(); ++i) {
        const MusicNote &note = notes[i];

        QTableWidgetItem *itemStart = new QTableWidgetItem(QString::number(note.startTime, 'f', 3));
        QTableWidgetItem *itemDur = new QTableWidgetItem(QString::number(note.duration, 'f', 3));
        QTableWidgetItem *itemFreq = new QTableWidgetItem(QString::number(note.frequency, 'f', 2));
        QTableWidgetItem *itemNote = new QTableWidgetItem(note.noteName);

        setItem(i, 0, itemStart);
        setItem(i, 1, itemDur);
        setItem(i, 2, itemFreq);
        setItem(i, 3, itemNote);
    }
}

void NoteTableView::clearNotes()
{
    setRowCount(0);
}
