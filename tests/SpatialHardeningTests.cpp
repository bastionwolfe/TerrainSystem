#include "Spatial/TerrainSpatial.h"
#include "Spatial/Transform.h"
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <type_traits>


namespace {
int checks = 0;
void check(bool value, const char* message) {
    ++checks;
    if (!value) throw std::runtime_error(message);
}
template<class Exception, class F>
void throws(F f, const char* message) {
    ++checks;
    try { f(); } catch (const Exception&) { return; }
    throw std::runtime_error(message);
}
bool near(float a, float b, float epsilon = 0.0001f) {
    return std::fabs(a - b) <= epsilon;
}
}

static_assert(Math::toRadians(0.0f) == 0.0f);
static_assert(Math::toDegrees(Math::Pi) > 179.99f);
static_assert(std::is_aggregate_v<Math::Vector3>);
static_assert(std::is_aggregate_v<Math::Quaternion>);
static_assert(std::is_aggregate_v<Spatial::Transform>);
static_assert(!std::is_constructible_v<Spatial::TerrainSpatial, Terrain::TerrainMap&&>);
static_assert(std::is_constructible_v<Spatial::TerrainSpatial, const Terrain::TerrainMap&>);

int main() try {
    using Math::Vector3;
    using Math::Quaternion;
    using Terrain::SubTileIndex;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    const float max = std::numeric_limits<float>::max();
    const float tiny = std::numeric_limits<float>::denorm_min();
    check(near(Math::sqrt(9.0f), 3.0f), "sqrt");
    check(near(Math::sqrt(tiny), std::sqrt(tiny), 1e-28f), "subnormal sqrt");
    check(near(Math::sin(Math::HalfPi), 1.0f), "sin");
    check(near(Math::cos(Math::Pi), -1.0f), "cos");
    check(near(Math::toDegrees(Math::Pi), 180.0f), "degrees");
    throws<std::invalid_argument>([&]{ Math::sqrt(nan); }, "sqrt NaN");
    throws<std::invalid_argument>([&]{ Math::sqrt(-1.0f); }, "sqrt negative");
    throws<std::invalid_argument>([&]{ Math::sin(inf); }, "sin infinity");
    throws<std::invalid_argument>([&]{ Math::cos(nan); }, "cos NaN");
    throws<std::invalid_argument>([&]{ Math::toRadians(inf); }, "radians infinity");
    throws<std::overflow_error>([&]{ Math::toDegrees(max); }, "degrees overflow");
    Vector3 a{3,4,0};
    check(near(a.length(),5), "vector length");
    check(near(a.normalized().x,0.6f), "normalized vector");
    check(Vector3{}.normalized().lengthSquared()==0, "zero vector normalization");
    check(a.dot({1,2,3})==11, "dot product");
    check(Vector3{1,0,0}.cross({0,1,0}).z==1, "cross product");
    throws<std::invalid_argument>([&]{ (void)(a / inf); }, "vector divide infinity");
    throws<std::invalid_argument>([&]{ (void)(a / 0); }, "vector divide zero");
    throws<std::invalid_argument>([&]{ (void)(a + Vector3{nan,0,0}); }, "vector NaN");
    throws<std::invalid_argument>([&]{ (void)a.componentDivide({1,inf,1}); }, "component infinity");
    throws<std::overflow_error>([&]{ (void)Vector3{max,0,0}.lengthSquared(); }, "length overflow");
    throws<std::underflow_error>([&]{ (void)Vector3{tiny,0,0}.normalized(); }, "length underflow");
    Vector3 staged{1,max,3};
    throws<std::overflow_error>([&]{ staged += Vector3{2,max,4}; }, "vector addition overflow");
    check(staged.x==1 && staged.y==max && staged.z==3, "atomic addition");
    throws<std::overflow_error>([&]{ staged *= 2; }, "vector multiplication overflow");
    check(staged.x==1 && staged.y==max && staged.z==3, "atomic multiplication");
    throws<std::invalid_argument>([&]{ staged /= 0; }, "atomic division zero");
    check(staged.x==1 && staged.y==max && staged.z==3, "atomic division");
    const auto q = Quaternion::fromAxisAngle({0,0,1}, Math::HalfPi);
    const auto rotated = q.rotate({1,0,0});
    check(near(rotated.x,0) && near(rotated.y,1), "quaternion rotation");
    const auto identity = q * q.inverse();
    check(near(identity.w,1) && near(identity.x,0) && near(identity.y,0) && near(identity.z,0), "quaternion inverse");
    check(near(Quaternion::nlerp(q,q,0.5f).w,q.w), "quaternion nlerp");
    throws<std::invalid_argument>([&]{ Quaternion{0,0,0,0}.normalized(); }, "zero quaternion");
    throws<std::invalid_argument>([&]{ Quaternion{nan,0,0,0}.inverse(); }, "NaN quaternion");
    throws<std::invalid_argument>([&]{ Quaternion::fromAxisAngle({0,0,0},1); }, "zero axis");
    throws<std::invalid_argument>([&]{ Quaternion::nlerp(q,q,nan); }, "NaN nlerp factor");
    throws<std::overflow_error>([&]{ (void)(Quaternion{max,0,0,0} * Quaternion{2,0,0,0}); }, "Hamilton overflow");
    Spatial::Transform t{};
    t.rotation=q; t.position={2,3,4}; t.scale={2,3,4};
    const auto back=t.inverseTransformPoint(t.transformPoint({1,2,3}));
    check(near(back.x,1) && near(back.y,2) && near(back.z,3), "transform round trip");
    t.scale.x=0;
    check(near(t.transformVector({1,0,0}).length(),0), "forward zero scale");
    throws<std::invalid_argument>([&]{ t.inverseTransformVector({1,0,0}); }, "inverse zero scale");
    t.position={1,max,3};
    throws<std::overflow_error>([&]{ t.translateWorld({2,max,4}); }, "translate overflow");
    check(t.position.x==1 && t.position.y==max && t.position.z==3, "atomic translation");
    t.reset();
    check(t.position.x==0 && t.rotation.w==1 && t.scale.x==1, "reset");
    Terrain::TerrainMap map(2,2);
    Spatial::TerrainSpatial spatial(map,2,3);
    for (auto value : {0.0f,-1.0f,nan,inf}) {
        throws<std::invalid_argument>([&]{ Spatial::TerrainSpatial invalid(map,value,1); }, "invalid tile scale");
        throws<std::invalid_argument>([&]{ Spatial::TerrainSpatial invalid(map,1,value); }, "invalid height scale");
    }
    check(!spatial.contains({nan,0,0}) && !spatial.contains({0,inf,0}), "nonfinite XY");
    check(spatial.contains({0,0,nan}), "ignore Z in containment");
    check(!spatial.contains({4,0,0}) && !spatial.contains({-1,0,0}), "half open boundary");
    throws<std::out_of_range>([&]{ spatial.sampleHeight({nan,0,0}); }, "invalid sample position");
    throws<std::out_of_range>([&]{ spatial.tileCenter({2,0}); }, "invalid tile");
    throws<std::out_of_range>([&]{ spatial.subTileCenter({{0,0},static_cast<SubTileIndex>(255)}); }, "invalid subtile");
    for (int y=0;y<2;++y) for(int x=0;x<2;++x) {
        Terrain::TileCoord tile{x,y};
        check(spatial.worldToTile(spatial.tileCenter(tile))==tile, "tile round trip");
        for (int i=0;i<4;++i) {
            Terrain::SubTileCoord sub{tile,static_cast<SubTileIndex>(i)};
            map.applyDeformation(sub,(1+x+y+i)*1000);
            const auto center=spatial.subTileCenter(sub);
            check(spatial.worldToSubTile(center)==sub, "subtile round trip");
            check(near(spatial.sampleHeight(center),center.z), "sample at subtile center");
            check(near(spatial.sampleRawHeight(center),center.z), "raw sample at center");
        }
    }
    Terrain::TerrainMap one(1,1);
    one.applyDeformation({{0,0},SubTileIndex::SouthEast},4000);
    one.applyDeformation({{0,0},SubTileIndex::NorthWest},8000);
    one.applyDeformation({{0,0},SubTileIndex::NorthEast},12000);
    Spatial::TerrainSpatial unit(one);
    check(near(unit.sampleHeight({0.5f,0.5f,0}),6), "bilinear midpoint");
    check(near(unit.sampleHeight({0,0,0}),0), "clamped southwest edge");
    check(near(unit.sampleHeight({0.999f,0.999f,0}),12), "clamped northeast edge");
    t.position={0.5f,0.5f,nan};
    unit.groundTransform(t,2);
    check(t.position.x==0.5f && t.position.y==0.5f && near(t.position.z,8), "grounding");
    throws<std::invalid_argument>([&]{ unit.groundTransform(t,inf); }, "invalid grounding offset");
    check(t.position.z==8, "atomic grounding");
    Spatial::TerrainSpatial largeHeight(one,1,max);
    throws<std::overflow_error>([&]{ largeHeight.sampleHeight({0.5f,0.5f,0}); }, "scaled height overflow");
    Spatial::TerrainSpatial tinyTiles(one,tiny,1);
    throws<std::overflow_error>([&]{ tinyTiles.subTileCenter({{0,0},SubTileIndex::NorthEast}); }, "center precision loss");
    check(near(spatial.sampleHeight({1.9999f,1.0f,0}),spatial.sampleHeight({2.0001f,1.0f,0}),0.01f), "cross-tile continuity");
    std::cout << checks << " checks passed\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << "FAILED: " << e.what() << '\n';
    return 1;
}
