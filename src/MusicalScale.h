#ifndef MUSICALSCALE_H
#define MUSICALSCALE_H

#include <QVector>
#include <QtMath>
#include <QMap>
#include <QString>

class MusicalScale
{
public:
    enum Type {
        Chromatic = 0,
        CMajor,
        GMajor,
        Pentatonic
    };

    MusicalScale(Type type = Chromatic);

    // Core Math: Find nearest valid frequency in the scale
    double snapFrequency(double inputFreq);
    
    // Core Math: Find nearest valid MIDI note
    int snapMidi(int inputMidi);

    void setType(Type type);
    Type getType() const { return m_type; }

private:
    Type m_type;
    QVector<int> m_validNotes; // 0-11 (C, C#, D...) relative to C

    void updateValidNotes();
    
    // Helper: Frequency to MIDI
    static double freqToMidi(double freq) {
        return 69.0 + 12.0 * qLn(freq / 440.0) / qLn(2.0);
    }
    
    // Helper: MIDI to Frequency
    static double midiToFreq(double midi) {
        return 440.0 * qPow(2.0, (midi - 69.0) / 12.0);
    }
};

#endif // MUSICALSCALE_H
