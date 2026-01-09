#ifndef CODEGENERATOR_H
#define CODEGENERATOR_H

#include <QString>
#include <QVector>
#include "AnalysisEngine.h"

class CodeGenerator
{
public:
    static QString generateCFile(const QVector<MusicNote> &notes, const QString &sourceName, double bpm = 120.0);

private:
    static QString getClosestNoteMacro(double freq);
    static QString getClosestDurationMacro(double duration, double bpm);
    static QString getClosestDurationMacroRecursive(double duration, double beatDuration);
};

#endif // CODEGENERATOR_H
