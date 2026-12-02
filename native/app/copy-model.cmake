# Run at every build of the app (CMakeLists.txt, btg_app_files): the beat model MODEL into the folder TO beside the program, when it differs;
# without the model (not fetched: native/tools/get-models.mjs) one line, and the build goes on.
if(EXISTS "${MODEL}")
    file(MAKE_DIRECTORY "${TO}")
    file(COPY_FILE "${MODEL}" "${TO}/beat_this.onnx" ONLY_IF_DIFFERENT)
else()
    message(STATUS "The program's folder has no beat model: ${MODEL} is missing (node native/tools/get-models.mjs fetches it); the app tracks the beats itself.")
endif()
