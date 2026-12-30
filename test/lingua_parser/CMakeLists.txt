lingua_add_parser_test(LinguaParserTest
  BlockStartWordFlushTest.cpp
  LinguaParserTest.cpp
  LinguaTranslatedWordsTest.cpp
  LinguaSidecarTest.cpp
  # Tooltip sentence keys (LinguaTranslatedWordsTest).
  ${REPO_ROOT}/src/modules/lingua/modes/interlinear/InterlinearPairing.cpp
  ${REPO_ROOT}/src/modules/lingua/utils/SentencePairing.cpp
  ${REPO_ROOT}/src/modules/lingua/utils/SentenceSplitter.cpp
  ${REPO_ROOT}/src/modules/lingua/utils/TextNormalize.cpp
  # Translated sidecar offsets (LinguaSidecarTest); the translator itself is stubbed.
  ${REPO_ROOT}/src/modules/lingua/parsers/TranslationHtmlRewriter.cpp
  ${REPO_ROOT}/src/modules/lingua/parsers/TranslationPairWalker.cpp
  ${REPO_ROOT}/src/modules/lingua/engines/TranslationEnginePolicy.cpp
)
