import json, sys, subprocess, numpy as np
from faster_whisper import WhisperModel
dev, ct = sys.argv[1], sys.argv[2]
m = WhisperModel("mobiuslabsgmbh/faster-whisper-large-v3-turbo", device=dev, compute_type=ct)
raw=subprocess.run(["ffmpeg","-v","error","-i","D:/Projekte/_temp/demo/lied.mp3","-ac","1","-ar","16000","-f","f32le","-"],capture_output=True).stdout
audio=np.frombuffer(raw,np.float32).copy()
seg, info = m.transcribe(audio, language="de", word_timestamps=True, vad_filter=False,
    initial_prompt="Wenn die Nacht den Himmel schließt, geht ein kleines Licht noch an. Ein Roboter sitzt still am See.")
out=[]
for s in seg:
    out.append({"start":s.start,"end":s.end,"text":s.text,"words":[{"w":w.word,"s":w.start,"e":w.end} for w in s.words]})
    print(f"{s.start:7.2f} {s.end:7.2f} {s.text}", flush=True)
json.dump(out, open("D:/Projekte/Raspberry Pi/dos-demo-getting8bit/werkzeug/whisper.json","w",encoding="utf-8"), ensure_ascii=False, indent=1)
