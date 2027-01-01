// 3.0.29-beta.58: a side's line ends in its own colour at a rounded corner when the side next to it has no width - it
// ran there to that side's colour, white when none was given: light dots at the ends of a tab's underline, of the
// lines between the shop's wares
#include <RmlUi/Core/Math.h>
#include <RmlUi/Core/Mesh.h>
#include <RmlUi/Core/MeshUtilities.h>
#include <RmlUi/Core/RenderBox.h>

#include "test.hpp"

namespace {

using Rml::ColourbPremultiplied;
const ColourbPremultiplied kGold(243, 198, 83), kWhite(255, 255, 255), kNone(0, 0, 0, 0);

Rml::Mesh bordered(Rml::EdgeSizes widths, const ColourbPremultiplied (&colours)[4]) {
    Rml::Mesh mesh;
    const Rml::RenderBox box({100, 30}, {0, 0}, widths, {8, 8, 8, 8});
    Rml::MeshUtilities::GenerateBackgroundBorder(mesh, box, kNone, colours);
    return mesh;
}
int others(const Rml::Mesh& mesh, ColourbPremultiplied than) {
    int n = 0;
    for (const Rml::Vertex& v : mesh.vertices) n += v.colour == than ? 0 : 1;
    return n;
}

}  // namespace

TEST(rml_border_keeps_its_colour_beside_a_side_of_no_width) {
    const Rml::Mesh under = bordered({0, 0, 2, 0}, {kWhite, kWhite, kGold, kWhite});  // top, right, bottom, left
    CHECK(under.vertices.size() > 8);
    CHECK_EQ(others(under, kGold), 0);
    const Rml::Mesh mark = bordered({0, 0, 0, 3}, {kWhite, kWhite, kWhite, kGold});
    CHECK(mark.vertices.size() > 8);
    CHECK_EQ(others(mark, kGold), 0);
}

// Two sides that both have a width still run into each other: of two colours, and out into a see-through one
TEST(rml_border_runs_from_one_side_into_the_next) {
    CHECK(others(bordered({2, 2, 2, 2}, {kWhite, kWhite, kGold, kWhite}), kGold) > 0);
    CHECK(others(bordered({2, 2, 2, 2}, {kNone, kNone, kGold, kNone}), kGold) > 0);
    CHECK_EQ(others(bordered({2, 2, 2, 2}, {kGold, kGold, kGold, kGold}), kGold), 0);
}
