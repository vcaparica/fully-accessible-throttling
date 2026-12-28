# Writes payload.rc: every file of the packaged mod as a resource, and a list that tells where each one goes.
# version.dll goes into the game's folder. Everything else goes into A11y: what is already in the package's
# A11y keeps its place, and the manuals and notices beside version.dll move into it.
file(GLOB_RECURSE PAYLOAD_FILES RELATIVE "${PAYLOAD_DIR}" "${PAYLOAD_DIR}/*")
list(SORT PAYLOAD_FILES)
set(RC "// Made by pack.cmake. The list first, then the files.\n900 RCDATA \"${CMAKE_BINARY_DIR}/payload.txt\"\n")
set(LIST "")
set(NUMBER 1000)
foreach(FILE ${PAYLOAD_FILES})
  if(FILE STREQUAL "version.dll" OR FILE MATCHES "^A11y/")
    set(WHERE "${FILE}")
  else()
    set(WHERE "A11y/${FILE}")
  endif()
  string(APPEND RC "${NUMBER} RCDATA \"${PAYLOAD_DIR}/${FILE}\"\n")
  string(APPEND LIST "${NUMBER}\t${WHERE}\n")
  math(EXPR NUMBER "${NUMBER} + 1")
  # A changed file must be packed again.
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PAYLOAD_DIR}/${FILE}")
endforeach()
file(WRITE "${CMAKE_BINARY_DIR}/payload.txt" "${LIST}")
file(WRITE "${CMAKE_BINARY_DIR}/payload.rc" "${RC}")
