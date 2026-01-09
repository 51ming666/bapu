import sys
import argparse
import numpy as np
import matplotlib
matplotlib.use('Agg') # Force headless backend
import librosa
import librosa.display
import matplotlib.pyplot as plt

def generate_spectrogram(input_file, output_file, width=1024, height=400):
    try:
        # Load audio
        y, sr = librosa.load(input_file, sr=None)
        
        # Compute STFT
        D = librosa.stft(y)
        S_db = librosa.amplitude_to_db(np.abs(D), ref=np.max)
        
        # Plot
        plt.figure(figsize=(width/100, height/100), dpi=100)
        librosa.display.specshow(S_db, sr=sr, x_axis='time', y_axis='linear', cmap='magma')
        plt.axis('off') # Hide axes for clean background image
        plt.tight_layout(pad=0)
        
        # Save
        plt.savefig(output_file, bbox_inches='tight', pad_inches=0)
        plt.close()
        
        # Output metadata for C++ to map coordinates
        duration = librosa.get_duration(y=y, sr=sr)
        print(f"DURATION={duration}")
        print(f"SAMPLE_RATE={sr}")
        print("SUCCESS")
        
    except Exception as e:
        print(f"ERROR: {str(e)}")
        sys.exit(1)

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description='Generate spectrogram image')
    parser.add_argument('input', help='Input audio file')
    parser.add_argument('output', help='Output image file')
    
    args = parser.parse_args()
    generate_spectrogram(args.input, args.output)
