# Additional clean files
cmake_minimum_required(VERSION 3.16)

if("${CONFIG}" STREQUAL "" OR "${CONFIG}" STREQUAL "Release")
  file(REMOVE_RECURSE
  "src/CMakeFiles/spectacular_autogen.dir/AutogenUsed.txt"
  "src/CMakeFiles/spectacular_autogen.dir/ParseCache.txt"
  "src/spectacular_autogen"
  "tests/CMakeFiles/capture_scope_test_autogen.dir/AutogenUsed.txt"
  "tests/CMakeFiles/capture_scope_test_autogen.dir/ParseCache.txt"
  "tests/CMakeFiles/document_session_test_autogen.dir/AutogenUsed.txt"
  "tests/CMakeFiles/document_session_test_autogen.dir/ParseCache.txt"
  "tests/CMakeFiles/export_hooks_test_autogen.dir/AutogenUsed.txt"
  "tests/CMakeFiles/export_hooks_test_autogen.dir/ParseCache.txt"
  "tests/CMakeFiles/filename_test_autogen.dir/AutogenUsed.txt"
  "tests/CMakeFiles/filename_test_autogen.dir/ParseCache.txt"
  "tests/CMakeFiles/history_store_test_autogen.dir/AutogenUsed.txt"
  "tests/CMakeFiles/history_store_test_autogen.dir/ParseCache.txt"
  "tests/capture_scope_test_autogen"
  "tests/document_session_test_autogen"
  "tests/export_hooks_test_autogen"
  "tests/filename_test_autogen"
  "tests/history_store_test_autogen"
  )
endif()
