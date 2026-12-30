# CMake generated Testfile for 
# Source directory: /mnt/c/Users/ariji/Desktop/github/FuraDB/tests
# Build directory: /mnt/c/Users/ariji/Desktop/github/FuraDB/build-debug/tests
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test([=[FuraDBBasicTest]=] "/mnt/c/Users/ariji/Desktop/github/FuraDB/build-debug/tests/FuraDBBasicTest")
set_tests_properties([=[FuraDBBasicTest]=] PROPERTIES  _BACKTRACE_TRIPLES "/mnt/c/Users/ariji/Desktop/github/FuraDB/tests/CMakeLists.txt;6;add_test;/mnt/c/Users/ariji/Desktop/github/FuraDB/tests/CMakeLists.txt;0;")
subdirs("parser")
subdirs("recovery")
subdirs("transaction")
subdirs("concurrency")
subdirs("optimizer")
subdirs("replication")
