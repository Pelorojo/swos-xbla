# Copies SRC to DST only when DST does not exist yet, so edits made in the
# build folder (swos.toml, gamecontrollerdb.txt) survive rebuilds.
if (NOT EXISTS "${DST}")
  file(COPY_FILE "${SRC}" "${DST}")
endif ()
