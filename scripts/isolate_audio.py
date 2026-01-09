import sys
import argparse
import numpy as np
import librosa
import soundfile as sf

def isolate_audio(input_file, output_file, t_start, t_end, f_min, f_max):
    try:
        # Load audio
        y, sr = librosa.load(input_file, sr=None)
        
        # STFT
        n_fft = 2048
        hop_length = 512
        D = librosa.stft(y, n_fft=n_fft, hop_length=hop_length)
        S_mag = np.abs(D)
        S_phase = np.angle(D)
        
        # Create mask
        # Time mapping
        frames = D.shape[1]
        t_duration = librosa.get_duration(y=y, sr=sr)
        f_start = int((t_start / t_duration) * frames)
        f_end = int((t_end / t_duration) * frames)
        
        # Freq mapping
        freqs = librosa.fft_frequencies(sr=sr, n_fft=n_fft)
        # Find bin indices
        bin_min = np.argmax(freqs >= f_min)
        bin_max = np.argmax(freqs >= f_max)
        if bin_max == 0: bin_max = len(freqs) - 1
        
        # Apply Mask (Keep selected, silence others)
        mask = np.zeros_like(S_mag)
        
        # Ensure indices are within bounds
        f_start = max(0, f_start)
        f_end = min(frames, f_end)
        bin_min = max(0, bin_min)
        bin_max = min(D.shape[0], bin_max)
        
        mask[bin_min:bin_max, f_start:f_end] = 1.0
        
        # Soft mask? Binary for now.
        D_isolated = D * mask
        
        # ISTFT
        y_isolated = librosa.istft(D_isolated, hop_length=hop_length)
        
        # Save
        sf.write(output_file, y_isolated, sr)
        
        print("SUCCESS")
        
    except Exception as e:
        print(f"ERROR: {str(e)}")
        sys.exit(1)

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description='Isolate audio content')
    parser.add_argument('input', help='Input audio file')
    parser.add_argument('output', help='Output wav file')
    parser.add_argument('--t_start', type=float, required=True)
    parser.add_argument('--t_end', type=float, required=True)
    parser.add_argument('--f_min', type=float, required=True)
    parser.add_argument('--f_max', type=float, required=True)

    args = parser.parse_args()
    isolate_audio(args.input, args.output, args.t_start, args.t_end, args.f_min, args.f_max)
