#ifndef MUSICDATA_H
#define MUSICDATA_H

#include <QString>
#include <QMetaType>

struct MusicNote {
    double startTime;
    double duration;
    double frequency;
    QString noteName;
};
Q_DECLARE_METATYPE(MusicNote)

#endif // MUSICDATA_H
