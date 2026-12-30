# CrossLingua fork tests. Included at the end of CMakeLists.txt: it adapts upstream's test targets to
# the fork's hooks from here, so upstream's own test files stay untouched.

# Upstream sources include their hooks as "modules/lingua/hooks/...".
target_include_directories(crosspoint_test_common INTERFACE ${REPO_ROOT}/src)

# The parser's Lingua layouts, which every target that compiles ChapterHtmlSlimParser.cpp links.
set(LINGUA_PARSER_SOURCES
  ${REPO_ROOT}/src/modules/lingua/layout/LinguaTextFlow.cpp
  ${REPO_ROOT}/src/modules/lingua/layout/PairedLayoutCoordinator.cpp
  ${REPO_ROOT}/src/modules/lingua/layout/ParsedTextLingua.cpp
  ${REPO_ROOT}/src/modules/lingua/modes/interlinear/InterlinearLayout.cpp
  ${REPO_ROOT}/src/modules/lingua/modes/side_by_side/SideBySideLayout.cpp
  ${REPO_ROOT}/src/modules/lingua/modes/word_lens/WordLensLayout.cpp
  ${REPO_ROOT}/src/modules/lingua/modes/word_lens/WordLensStrip.cpp
  ${REPO_ROOT}/src/modules/lingua/services/TranslatedContentDetector.cpp
  ${REPO_ROOT}/src/modules/lingua/wordlens/LensText.cpp
)
set(LINGUA_TEST_STUBS ${CMAKE_CURRENT_SOURCE_DIR}/lingua_parser/stubs)

target_sources(ChapterHtmlSlimParserTest PRIVATE ${LINGUA_PARSER_SOURCES})
target_include_directories(ChapterHtmlSlimParserTest PRIVATE ${LINGUA_TEST_STUBS})

# Upstream's font stubs have no glyph fallback, so its cache-manager test gets an empty hook.
target_include_directories(FontCacheManagerTest BEFORE PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/font_cache_manager_crosslingua)

# lingua_add_parser_test(<name> <sources>...): a fork test built from upstream's parser test target --
# its library sources and include paths, so a source upstream adds there is picked up here too. The
# caller's stubs directory, when it has one, and the shared fork stubs come first.
function(lingua_add_parser_test name)
  get_target_property(upstream_sources ChapterHtmlSlimParserTest SOURCES)
  list(FILTER upstream_sources INCLUDE REGEX "^${REPO_ROOT}/(lib|src/modules)/")
  get_target_property(upstream_includes ChapterHtmlSlimParserTest INCLUDE_DIRECTORIES)
  add_executable(${name} ${ARGN} ${LINGUA_TEST_STUBS}/../LinguaLinkStubs.cpp ${LINGUA_TEST_STUBS}/../HyphenatorStub.cpp
    ${upstream_sources})
  if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/stubs)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/stubs)
  endif()
  target_include_directories(${name} PRIVATE ${LINGUA_TEST_STUBS} ${upstream_includes})
  target_link_libraries(${name} PRIVATE crosspoint_test_common GTest::gtest_main expat)
  gtest_discover_tests(${name})
endfunction()

add_subdirectory(crosslingua_ota)
add_subdirectory(lingua_hyphenation)
add_subdirectory(lingua_parser)
add_subdirectory(lingua_section)
add_subdirectory(text_normalize)
add_subdirectory(translation_pair_walker)
add_subdirectory(word_lens_format)
add_subdirectory(word_lens_layout)
