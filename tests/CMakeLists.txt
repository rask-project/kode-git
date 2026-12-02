qt_add_executable(tst_git tst_git.cpp)
target_link_libraries(tst_git PRIVATE git_core Qt6::Test)
target_compile_options(tst_git PRIVATE -fno-exceptions)
add_test(NAME tst_git COMMAND tst_git)
