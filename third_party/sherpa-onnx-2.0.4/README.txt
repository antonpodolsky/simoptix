Licence texts of sherpa-onnx 2.0.4, https://github.com/k2-fsa/sherpa-onnx, which runs the Coach Overlay's
voice model, and of the libraries in it. The build downloads sherpa-onnx's own build for Windows, with ONNX
Runtime, and checks its SHA-256 (src/overlays/speech/CMakeLists.txt). Only simoptix_speech.exe links it. An
install has both texts beside that program:
THIRD_PARTY_LICENSES.txt: the libraries, and the text of each licence.
ONNXRUNTIME_NOTICES.txt: ThirdPartyNotices.txt of ONNX Runtime 1.28.2, for the libraries in it.
