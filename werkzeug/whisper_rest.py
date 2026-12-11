import json, sys, subprocess, numpy as np
from faster_whisper import WhisperModel
off=float(sys.argv[1])
m = WhisperModel("mobiuslabsgmbh/faster-whisper-large-v3-turbo", device="cpu", compute_type="int8", cpu_threads=4)
raw=subprocess.run(["ffmpeg","-v","error","-ss",str(off),"-t",sys.argv[2] if len(sys.argv)>2 else "999","-i","D:/Projekte/_temp/demo/lied.mp3","-ac","1","-ar","16000","-f","f32le","-"],capture_output=True).stdout
audio=np.frombuffer(raw,np.float32).copy()
seg, info = m.transcribe(audio, language="de", word_timestamps=True, vad_filter=False,
    initial_prompt=sys.argv[3] if len(sys.argv)>3 else "Ich bin nur gebaut. Doch ich fühle etwas. Mond, hörst du mich?")
with open(f"whisper_rest_{int(off)}.txt","w",encoding="utf-8") as f:
  for s in seg:
    line=f"{s.start+off:7.2f} {s.end+off:7.2f} {s.text} | "+" ".join(f"{w.word.strip()}@{w.start+off:.2f}" for w in s.words)
    f.write(line+"\n"); f.flush()
