# The notes the Python original of Basic Pitch (0.4.0, its defaults, the ONNX model) finds in an audio file, as JSON:
# [{ "start", "end", "pitch", "amplitude" }], start and end in seconds. Reference for native/core/tests/test_notes.cpp.
#   python native/tools/notes-reference.py <audio> <out.json>
# Runs in an environment with basic-pitch and onnxruntime (outside the repository: C:\dev\samples-raw\tools\basicpitch-venv).
import json
import sys

from basic_pitch import FilenameSuffix, build_icassp_2022_model_path
from basic_pitch.inference import predict

_, _, notes = predict(sys.argv[1], build_icassp_2022_model_path(FilenameSuffix.onnx))
rows = sorted(({"start": round(float(s), 6), "end": round(float(e), 6), "pitch": int(p), "amplitude": round(float(a), 6)}
               for s, e, p, a, *_ in notes), key=lambda n: (n["start"], n["pitch"]))
with open(sys.argv[2], "w", encoding="utf-8") as out:
    json.dump(rows, out, indent=1)
print(f"{len(rows)} notes -> {sys.argv[2]}")
