#include "renderer.h"

#include <gtest/gtest.h>

#include <glm/glm.hpp>

// Boilerplate smoke tests for the scaffold. Real suites (Geometry, Bsp, Portals, Pvs, Csg) land with the tutorial lessons.

TEST(PvsSmoke, Truth) { EXPECT_TRUE(true); }

TEST(PvsSmoke, GlmBasics)
{
  const glm::vec3 a(1.0f, 2.0f, 3.0f);
  const glm::vec3 b(1.0f, 1.0f, 1.0f);
  EXPECT_EQ(a + b, glm::vec3(2.0f, 3.0f, 4.0f));
}

TEST(Renderer, ClearColorRoundTrip)
{
  Renderer        r;
  const glm::vec4 c(0.1f, 0.2f, 0.3f, 1.0f);
  r.set_clear_color(c);
  EXPECT_EQ(r.get_clear_color(), c);
}
