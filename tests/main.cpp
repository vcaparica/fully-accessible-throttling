#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

TEST_CASE("the build is 32-bit, like the game") { CHECK(sizeof(void*) == 4); }
