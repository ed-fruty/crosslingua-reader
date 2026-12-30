# Section-level tests for translated sidecars (source kind, offset spaces). The Epub and
# FontCacheManager stubs here are richer than the parser suite's.
lingua_add_parser_test(LinguaSectionTest
  LinguaSectionTest.cpp
  ${REPO_ROOT}/lib/Epub/Epub/Section.cpp
  ${REPO_ROOT}/src/modules/lingua/services/LinguaSectionSupport.cpp
)
