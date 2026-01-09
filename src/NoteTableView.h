#ifndef NOTETABLEVIEW_H
#define NOTETABLEVIEW_H

#include <QTableWidget>
#include <QVector>
#include "AnalysisEngine.h" // For MusicNote struct

class NoteTableView : public QTableWidget
{
    Q_OBJECT
public:
    explicit NoteTableView(QWidget *parent = nullptr);

    void setNotes(const QVector<MusicNote> &notes);
    void clearNotes();

};

#endif // NOTETABLEVIEW_H
