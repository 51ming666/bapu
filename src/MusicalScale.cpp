#include "MusicalScale.h"
#include <QtMath>
#include <QDebug>

MusicalScale::MusicalScale(Type type)
{
    setType(type);
}

void MusicalScale::setType(Type type)
{
    m_type = type;
    updateValidNotes();
}

void MusicalScale::updateValidNotes()
{
    m_validNotes.clear();
    
    switch (m_type) {
    case Chromatic:
        // All 12 notes valid
        for (int i = 0; i < 12; ++i) m_validNotes.append(i);
        break;
        
    case CMajor:
        // C, D, E, F, G, A, B (White Keys)
        // 0, 2, 4, 5, 7, 9, 11
        m_validNotes << 0 << 2 << 4 << 5 << 7 << 9 << 11;
        break;
        
    case GMajor:
        // G Major: G, A, B, C, D, E, F#
        // F# is 6.
        // G(7), A(9), B(11), C(0), D(2), E(4), F#(6)
        m_validNotes << 0 << 2 << 4 << 6 << 7 << 9 << 11;
        break;
        
    case Pentatonic:
        // C Major Pentatonic: C, D, E, G, A
        // 0, 2, 4, 7, 9
        m_validNotes << 0 << 2 << 4 << 7 << 9;
        break;
    }
    
    // Sort just in case
    std::sort(m_validNotes.begin(), m_validNotes.end());
}

int MusicalScale::snapMidi(int inputMidi)
{
    if (m_type == Chromatic) return inputMidi;
    
    int octave = inputMidi / 12;
    int noteClass = inputMidi % 12;
    if (noteClass < 0) noteClass += 12;
    
    // Find closest valid note class
    int closestDiff = 999;
    int bestClass = -1;
    
    for (int valid : m_validNotes) {
        int diff = qAbs(valid - noteClass);
        // Handle wrap-around (e.g. B->C is 1 semitone)
        if (diff > 6) diff = 12 - diff;
        
        if (diff < closestDiff) {
            closestDiff = diff;
            bestClass = valid;
        } else if (diff == closestDiff) {
           // Preference logic? e.g. snap down for slides?
           // For now, simple first match
        }
    }
    
    // Reconstruct MIDI
    // We need to decide if we snapped UP or DOWN across octave boundary
    // Simple case: same octave
    int snappedMidi = octave * 12 + bestClass;
    
    // Check if wrapping made it closer to next/prev octave?
    // Actually, just find the absolute closest neighbor in linear space
    // Optimization: Compare snappedMidi, snappedMidi+12, snappedMidi-12
    
    int finalMidi = snappedMidi;
    double minErr = qAbs((double)inputMidi - snappedMidi);
    
    if (qAbs((double)inputMidi - (snappedMidi + 12)) < minErr) finalMidi = snappedMidi + 12;
    if (qAbs((double)inputMidi - (snappedMidi - 12)) < minErr) finalMidi = snappedMidi - 12;
    
    return finalMidi;
}

double MusicalScale::snapFrequency(double inputFreq)
{
    if (inputFreq <= 0) return 0;
    
    // 1. Convert to fractional MIDI
    double rawMidi = freqToMidi(inputFreq);
    
    // 2. Round to nearest integer
    int rounded = qRound(rawMidi);
    
    // 3. Snap that integer to scale
    int snapped = snapMidi(rounded);
    
    // 4. Convert back to frequency
    return midiToFreq(snapped);
}
