#pragma once

#include "flight.hpp"
#include "collision.hpp"
#include "sky.hpp"
#include "city_lamps.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace woj::mission {

struct WorldVertex {
    float x, y, z, u, v, r, g, b; // UV and RGB normalized to 0..1
};

struct WorldBatch {
    int texture; // disc material resource ID, or -1 for vertex colour only
    std::uint32_t first, count;
};

// The map light (docs/SURFACE-SHADING.md#lamps): one GRD lamp of a region,
// from city-lamps.bin (WOJCLT3). owner: the coarse cell (x>>17, z>>17) whose
// candidate lists hold it.
struct MapLamp {
    std::int32_t x=0,y=0,z=0;
    std::uint16_t colour=0,radius=0; // radius & 255 is the flicker channel
    std::int16_t owner_x=0,owner_z=0;
};

struct WorldMesh {
    struct LightGroup {
        steering::Vector origin{};
        std::uint32_t first=0,count=0;
        bool horizontal_distance=false;
        std::array<CityLamp,2> lamps{};
        // The map light: 1 ground (every lamp in reach of a corner), 2 a placed
        // piece (the lamps behind its two slots, -1 empty), 0 none. Its lamps
        // are lamp_indices[lamp_first, lamp_first+lamp_count).
        std::uint8_t lamp_kind=0;
        std::uint32_t lamp_first=0,lamp_count=0;
    };
    bool has_city_lamps=false;
    bool has_map_lamps=false; // a group lists a lamp in city-lamps.bin
    std::shared_ptr<const std::vector<MapLamp>> map_lamps; // the region's table
    std::vector<std::int32_t> lamp_indices;
    int source_model=0;
    std::vector<std::uint8_t> prelit_shades; // Orbital variant's original modulation before local lights.
    std::vector<LightGroup> light_groups; // Original GRD placed-model selection origins.
    std::uint16_t shape_flags=0; // original SHP header, including bit0x20 camera-facing
    std::vector<std::int16_t> override_shades; // authored laser Gouraud corner weights
    std::vector<std::uint16_t> face_flags; // one per triangle; source translucency and direct RGB
    std::vector<std::array<std::int16_t,4>> normals;
    bool baked_light=false;
    std::vector<WorldVertex> vertices;
    std::vector<WorldBatch> batches;
};
// Whether the blended faces of a shape are drawn from their front only. The
// original tests a model's faces against their authored planes (GP3DGR 800d26cc)
// but draws every face of a camera-facing shape, whichever way it is wound
// (800fb6d8; 800e0f44 in space): SHP 4976, 4978 and 5092 are wound away from the
// camera, and 3041 has a face each way. Without model-shapes.bin the header is 0.
inline bool blended_front_only(std::uint16_t shape_flags) {return !(shape_flags&0x20);}
struct FragmentGeometry {
    int group=0;
    steering::Vector centre{};
    WorldMesh mesh;
};

struct SpaceSky {
    WorldMesh far_background, near_background;
    std::vector<std::array<WorldMesh,2>> backgrounds;
    std::vector<unsigned> sector_backgrounds;
    std::vector<SpaceStar> stars;
    std::vector<SpaceScenery> regions;
    std::vector<WorldMesh> lit_models;
    std::map<int,std::vector<std::array<std::int16_t,4>>> debris_normals;
};

struct WorldTexture {
    std::uint32_t width, height;
    std::vector<unsigned char> rgba;
};

struct WorldAnimation {
    std::uint32_t period_ms;
    std::vector<int> frames;
};

struct HierarchyNode {
    std::uint32_t name;
    int parent;
    steering::Matrix basis;
    steering::Vector position;
};
struct ShapeBinding {
    std::uint32_t name, children, node, shape, transform;
};

struct GateRecord {
    std::array<std::int32_t,3> location;
    std::uint8_t flags, destination;
    std::uint16_t heading;
};

struct WorldRegion {
    std::array<std::uint8_t,3> sky_colour{30,0,0};
    struct PlacedRange { CollisionData::PlacementKey key; std::uint32_t first,count; };
    struct Replacement { CollisionData::PlacementKey key; int model; WorldMesh geometry; };
    std::vector<PlacedRange> placed_ranges;
    std::vector<Replacement> replacements;
    WorldMesh geometry, force_field;
    std::vector<Aabb> solids;
    std::int32_t ground_x = 0, ground_z = 0;
    std::uint32_t ground_columns = 0, ground_rows = 0;
    std::vector<std::int32_t> ground;
    std::vector<GateRecord> gates, links;
    Aabb play_bounds, domain;
    double ground_at(double x, double z) const;
};

// One piece of a completed cockpit, drawn in its PAL cockpit SHP's basis:
// the first game's Havoc pieces around SHP 3044 and the authored Corsair
// pieces around SHP 3851, the authored Raptor pieces around SHP 3494 and the
// authored Rhino pieces around SHP 3658. See docs/COCKPIT.md and cockpit_assets.py.
inline constexpr int cockpit_texture_base=0x7F000000;
enum class CockpitSlot : std::uint8_t {
    before_centre=0, // depth-tested, before the PAL SHP (Havoc braces and sills)
    after_centre=1,  // depth-tested, after the PAL SHP
    hull=2,          // no depth, stored far-to-near order, before the cockpit's depth clear
    backdrop=3,      // no depth, stored order, after the hull: fills what the PAL SHP leaves open
};
struct CockpitPart {
    int shape=3044;          // PAL cockpit SHP this part completes (3044 Havoc, 3851 Corsair, 3494 Raptor, 3658 Rhino)
    CockpitSlot slot=CockpitSlot::before_centre;
    int source=0;            // first-game SHP resource, exterior SHP 953 for the Corsair hull, or 0 for authored faces
    WorldMesh mesh;
};

struct WorldData {
    bool has_grd_lighting=false;
    // The map light's cache (city-lamps.bin, WOJCLT3): none when the world has
    // no city light groups, missing when only WOJCLT2 is present, invalid with
    // the reason in map_light_error.
    enum class MapLight { none, ready, missing, invalid } map_light=MapLight::none;
    std::string map_light_error;
    CollisionData collision;
    SpaceSky sky;
    std::vector<WorldRegion> regions;
    std::size_t spawn_region = 0;
    std::map<int, WorldMesh> models;
    std::map<int, std::uint16_t> model_scales;
    std::map<int, int> model_radii; // original drawable bounding sphere, distinct from collision half-size
    std::map<int,std::map<int,FragmentGeometry>> fragments;
    std::map<int, WorldTexture> textures;
    std::map<int, unsigned> texture_blends; // Original image ABR: half/add/subtract/quarter-add.
    std::map<int, WorldAnimation> animations;
    std::map<int, std::vector<HierarchyNode>> hierarchies;
    std::map<int, std::vector<ShapeBinding>> shape_trees;
    std::vector<CockpitPart> cockpit_completion; // empty when the mission cache has none
    Vec3 spawn;
    std::uint16_t heading = 0;
};

WorldData load_world(const std::filesystem::path& file);

} // namespace woj::mission
