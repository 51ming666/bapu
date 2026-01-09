import numpy as np
import soundfile as sf
import os

def generate_tone(freq, duration, sr=44100):
    t = np.linspace(0, duration, int(sr * duration), False)
    return 0.5 * np.sin(2 * np.pi * freq * t)

def generate_example():
    sr = 44100
    bpm = 120
    q = 60 / bpm # Quarter note duration
    
    # Twinkle Twinkle Little Star Notes (C4 based)
    # C4: 261.63, G4: 392.00, A4: 440.00, F4: 349.23, E4: 329.63, D4: 293.66
    notes = [
        (261.63, q), (261.63, q), (392.00, q), (392.00, q), (440.00, q), (440.00, q), (392.00, q*2), # Twinkle twinkle little star
        (349.23, q), (349.23, q), (329.63, q), (329.63, q), (293.66, q), (293.66, q), (261.63, q*2)  # How I wonder what you are
    ]
    
    audio = np.array([])
    for freq, dur in notes:
        tone = generate_tone(freq, dur, sr)
        # Add slight decay/envelope
        envelope = np.linspace(1, 0.5, len(tone))
        tone = tone * envelope
        # Add logic to append silence between notes? 
        # For simple transcription test, connected is fine, or tiny gap.
        audio = np.concatenate((audio, tone, np.zeros(int(sr*0.05))))

    output_path = "resources/example.wav"
    os.makedirs(os.path.dirname(output_path), exist_ok=True)
    sf.write(output_path, audio, sr)
    print(f"Generated {output_path}")

if __name__ == "__main__":
    generate_example()
