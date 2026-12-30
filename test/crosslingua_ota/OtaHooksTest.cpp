#include <gtest/gtest.h>

#include "modules/lingua/hooks/OtaHooks.h"

using crosslingua_ota::isNewerThan;

TEST(CrossLinguaOta, OrdersForkVersionThenUpstreamBase) {
  EXPECT_TRUE(isNewerThan("v1.8.0+crosspoint.2.0.0", "1.7.0+crosspoint.2.1.0"));
  EXPECT_FALSE(isNewerThan("v1.6.9+crosspoint.3.0.0", "1.7.0+crosspoint.2.0.0"));
  EXPECT_TRUE(isNewerThan("v1.7.0+crosspoint.2.1.0", "1.7.0+crosspoint.2.0.0"));
  EXPECT_FALSE(isNewerThan("v1.7.0+crosspoint.2.0.0", "1.7.0+crosspoint.2.0.0"));
  EXPECT_TRUE(isNewerThan("v1.7.0+crosspoint.2.0.0", "1.7.0-rc+crosspoint.2.0.0.05c6cf8"));
  EXPECT_TRUE(isNewerThan("v1.7.0+crosspoint.2.1.0", "1.7.0-dev-main-abc+crosspoint.2.1.0"));
  EXPECT_FALSE(isNewerThan("v1.7.0-rc+crosspoint.2.1.0", "1.7.0+crosspoint.2.1.0"));
  EXPECT_TRUE(isNewerThan("v1.7.0+crosspoint.2.0.0", "1.7.0"));
  EXPECT_FALSE(isNewerThan("nightly", "1.7.0+crosspoint.2.0.0"));
}

TEST(CrossLinguaOta, AssetNameDropsPrefixAndMetadata) {
  char name[48];
  crosslingua_ota::assetName(name, sizeof(name), "v1.7.0+crosspoint.2.0.0", "-x3-x4");
  EXPECT_STREQ(name, "crosslingua-1.7.0-x3-x4.bin");
}
