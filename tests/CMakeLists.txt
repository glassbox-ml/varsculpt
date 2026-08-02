add_executable(varsculpt_tests
  main.cpp
)

target_link_libraries(varsculpt_tests PRIVATE varsculpt_core)

add_test(NAME varsculpt_tests COMMAND varsculpt_tests)
