#include "world.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <set>
#include <stdexcept>

namespace woj::mission {
namespace {
class Reader {
public:
    explicit Reader(const std::filesystem::path& path) : in(path, std::ios::binary) {
        if (!in) throw std::runtime_error("Cannot open mission world: " + path.u8string());
    }

    void bytes(void* p, std::size_t n) {
        if (n && !in.read(static_cast<char*>(p), static_cast<std::streamsize>(n)))
            throw std::runtime_error("Incomplete mission world cache");
    }

    template<class T> T scalar() {
        T result{};
        bytes(&result, sizeof result);
        return result;
    }

    std::uint32_t count(std::uint32_t max) {
        const auto value = scalar<std::uint32_t>();
        if (value > max) throw std::runtime_error("Invalid mission world count");
        return value;
    }

    WorldMesh mesh(const std::map<int, WorldTexture>& textures) {
        WorldMesh mesh;
        const auto batches = count(8192);
        mesh.batches.reserve(batches);
        for (std::uint32_t b = 0; b < batches; ++b) {
            const int material = scalar<std::int32_t>();
            const auto count_vertices = count(8000000);
            const auto first = mesh.vertices.size();
            if ((material != -1 && textures.count(material) == 0) || count_vertices % 3 ||
                first + count_vertices > 16000000) throw std::runtime_error("Invalid world triangle batch");
            mesh.batches.push_back({material, static_cast<std::uint32_t>(first), count_vertices});
            mesh.vertices.resize(first + count_vertices);
            if (count_vertices) bytes(mesh.vertices.data() + first, sizeof(WorldVertex) * count_vertices);
        }
        // Imported meshes are immutable in size. Release geometric-growth slack
        // once, rather than retaining it for the whole mission on low-RAM PCs.
        mesh.vertices.shrink_to_fit();
        return mesh;
    }

    bool finished() { return in.peek() == std::char_traits<char>::eof(); }

private:
    std::ifstream in;
};
} // namespace

WorldData load_world(const std::filesystem::path& path) {
    static_assert(sizeof(WorldVertex) == sizeof(float) * 8);
    const std::uint16_t little = 1;
    if (*reinterpret_cast<const unsigned char*>(&little) != 1)
        throw std::runtime_error("Mission world cache requires a little-endian host");
    Reader in(path);
    char magic[8];
    in.bytes(magic, sizeof magic);
    if (std::memcmp(magic, "WOJWLD5\0", sizeof magic) != 0)
        throw std::runtime_error("Unrecognised mission world cache");
    WorldData result;
    result.spawn = {in.scalar<double>(), in.scalar<double>(), in.scalar<double>()};
    result.heading = static_cast<std::uint16_t>(in.count(65535));
    const auto texture_count = in.count(8192);
    for (std::uint32_t i = 0; i < texture_count; ++i) {
        const auto id = in.count(65535);
        WorldTexture texture;
        texture.width = in.count(2048);
        texture.height = in.count(2048);
        if (!texture.width || !texture.height) throw std::runtime_error("Empty world texture");
        texture.rgba.resize(texture.width * texture.height * 4u);
        in.bytes(texture.rgba.data(), texture.rgba.size());
        if (!result.textures.emplace(id, std::move(texture)).second)
            throw std::runtime_error("Duplicate world material");
    }
    const auto blend_path=path.parent_path()/"texture-blend.bin";
    if(std::filesystem::exists(blend_path)) {
        Reader blend(blend_path);char header[8];blend.bytes(header,8);
        if(std::memcmp(header,"WOJABR1\0",8))throw std::runtime_error("Invalid texture blend cache");
        if(blend.count(8192)!=result.textures.size())throw std::runtime_error("Texture blend count mismatch");
        for(std::size_t i=0;i<result.textures.size();++i) {
            const auto id=blend.scalar<std::uint32_t>(),mode=blend.count(3);
            if(!result.textures.count(id) || !result.texture_blends.emplace(id,mode).second)
                throw std::runtime_error("Invalid texture blend material");
        }
        if(!blend.finished())throw std::runtime_error("Trailing texture blend cache data");
    }
    const auto model_count = in.count(8192);
    for (std::uint32_t i = 0; i < model_count; ++i) {
        const auto id = in.count(65535);
        if (!result.models.emplace(id, in.mesh(result.textures)).second)
            throw std::runtime_error("Duplicate world model");
    }
    const auto animations = in.count(8192);
    for (std::uint32_t i = 0; i < animations; ++i) {
        const auto id = in.count(65535);
        WorldAnimation animation;
        animation.period_ms = in.count(65535);
        const auto count = in.count(65535);
        if (!count || !animation.period_ms || !result.textures.count(id))
            throw std::runtime_error("Invalid world material animation");
        animation.frames.reserve(count);
        for (std::uint32_t j = 0; j < count; ++j) {
            const auto frame = in.count(65535);
            if (!result.textures.count(frame)) throw std::runtime_error("Missing animation frame");
            animation.frames.push_back(static_cast<int>(frame));
        }
        if (!result.animations.emplace(id, std::move(animation)).second)
            throw std::runtime_error("Duplicate world material animation");
    }
    auto read_bounds=[&]() -> Aabb {
        std::array<std::int32_t,6> b;
        in.bytes(b.data(),sizeof b);
        return {{double(b[0]),double(b[1]),double(b[2])},{double(b[3]),double(b[4]),double(b[5])}};
    };
    auto count_regions=in.count(256);
    if (!count_regions) throw std::runtime_error("Empty mission world");
    result.regions.resize(count_regions);
    for (auto& region:result.regions) {
        region.geometry=in.mesh(result.textures);
        region.force_field=in.mesh(result.textures);
        region.play_bounds=read_bounds();
        region.domain=read_bounds();
        region.ground_x=in.scalar<std::int32_t>();
        region.ground_z=in.scalar<std::int32_t>();
        region.ground_columns=in.count(2048);
        region.ground_rows=in.count(2048);
        region.ground.resize(region.ground_columns*region.ground_rows);
        if (!region.ground.empty()) in.bytes(region.ground.data(),region.ground.size()*sizeof(std::int32_t));
        const auto solids=in.count(1000000);
        region.solids.reserve(solids);
        for (unsigned i=0;i<solids;++i) {
            std::array<float,6> box;
            in.bytes(box.data(),sizeof box);
            region.solids.push_back({{box[0],box[1],box[2]},{box[3],box[4],box[5]}});
        }
        region.gates.resize(in.count(255));
        region.links.resize(in.count(255));
        static_assert(sizeof(GateRecord)==16);
        for(auto* records : {&region.gates,&region.links})
            if(!records->empty()) in.bytes(records->data(),records->size()*sizeof(GateRecord));
    }
    result.spawn_region=in.count(count_regions-1);
    if (!in.finished()) throw std::runtime_error("Trailing data after world geometry");
    const auto ranges_path=path.parent_path()/"placed-ranges.bin";
    if (std::filesystem::exists(ranges_path)) {
        Reader ranges(ranges_path);
        for(auto& region:result.regions) {
            region.placed_ranges.resize(ranges.count(1000000));
            unsigned end=0;
            for(auto& span:region.placed_ranges) {
                ranges.bytes(span.key.data(),8);
                span.first=ranges.scalar<std::uint32_t>();span.count=ranges.scalar<std::uint32_t>();
                if(span.first<end || !span.count || span.first%3 || span.count%3 ||
                   std::uint64_t(span.first)+span.count>region.geometry.vertices.size())
                    throw std::runtime_error("Invalid removable city mesh range");
                end=span.first+span.count;
            }
        }
        if(!ranges.finished()) throw std::runtime_error("Trailing removable city mesh data");
    }
    const auto replacements_path=path.parent_path()/"placed-replacements.bin";
    if (std::filesystem::exists(replacements_path)) {
        Reader input(replacements_path);
        for(auto& region:result.regions) {
            region.replacements.resize(input.count(100000));
            for(auto& variant:region.replacements) {
                input.bytes(variant.key.data(),8);
                variant.model=input.scalar<std::int32_t>();
                if(!result.models.count(variant.model)) throw std::runtime_error("Unknown replacement SHP");
                variant.geometry=input.mesh(result.textures);
            }
        }
        if(!input.finished()) throw std::runtime_error("Trailing replacement SHP data");
    }
    const auto scales_path=path.parent_path()/"model-scales.bin";
    if (std::filesystem::exists(scales_path)) {
        Reader scales(scales_path);
        while (!scales.finished()) {
            int model=scales.scalar<std::uint16_t>();
            auto scale=scales.scalar<std::uint16_t>();
            if (!result.models.count(model) || !result.model_scales.emplace(model,scale).second)
                throw std::runtime_error("Invalid visible model scale record");
        }
    }
    const auto sky_path = path.parent_path() / "sky.bin";
    const auto shapes_path=path.parent_path()/"model-shapes.bin";
    if(std::filesystem::exists(shapes_path)) {
        Reader shapes(shapes_path);shapes.bytes(magic,sizeof magic);
        if(std::memcmp(magic,"WOJSHP1\0",sizeof magic))throw std::runtime_error("Unrecognised SHP header cache");
        const auto count=shapes.count(65536);
        if(count!=result.models.size())throw std::runtime_error("SHP header model count mismatch");
        std::set<int> seen;
        for(unsigned i=0;i<count;++i) {
            const auto id=shapes.scalar<std::uint16_t>(),flags=shapes.scalar<std::uint16_t>();
            const auto found=result.models.find(id);
            if(found==result.models.end() || !seen.insert(id).second)throw std::runtime_error("Invalid SHP header model");
            found->second.shape_flags=flags;
        }
        if(!shapes.finished())throw std::runtime_error("Trailing SHP header data");
    }
    if (std::filesystem::exists(sky_path)) {
        Reader sky(sky_path);
        sky.bytes(magic, sizeof magic);
        if (std::memcmp(magic, "WOJSKY3\0", sizeof magic))
            throw std::runtime_error("Unrecognised orbital sky cache");
        result.sky.far_background = sky.mesh(result.textures);
        result.sky.near_background = sky.mesh(result.textures);
        const auto stars = sky.count(371);
        if (stars != 371) throw std::runtime_error("Incomplete orbital star table");
        result.sky.stars.resize(stars);
        static_assert(sizeof(SpaceStar) == 10);
        sky.bytes(result.sky.stars.data(), stars * sizeof(SpaceStar));
        const auto regions = sky.count(128);
        if (regions != result.regions.size()) throw std::runtime_error("Orbital region count mismatch");
        for (unsigned i = 0; i < regions; ++i) {
            auto& region = result.sky.regions.emplace_back();
            region.center = {double(sky.scalar<int>()), double(sky.scalar<int>()), double(sky.scalar<int>())};
            region.radius = sky.scalar<int>();
            const auto compounds = sky.count(4096);
            for (unsigned j = 0; j < compounds; ++j) {
                auto& parts = region.compounds.emplace_back();
                const auto count = sky.count(16);
                if (!count) throw std::runtime_error("Empty orbital compound");
                for (unsigned k = 0; k < count; ++k) {
                    auto& part = parts.emplace_back();
                    part.position = {double(sky.scalar<int>()), double(sky.scalar<int>()), double(sky.scalar<int>())};
                    sky.bytes(part.matrix.data(), sizeof(part.matrix));
                    const auto lods = sky.scalar<std::uint16_t>();
                    if (!lods || lods > 32) throw std::runtime_error("Invalid orbital detail chain");
                    for (unsigned l = 0; l < lods; ++l) {
                        const int model = sky.scalar<int>(), far = sky.scalar<int>();
                        if (!result.models.count(model)) throw std::runtime_error("Missing orbital detail mesh");
                        part.lods.push_back({model, far, sky.count(65535)});
                    }
                }
            }
        }
        const auto variants = sky.count(65535);
        for (unsigned i = 0; i < variants; ++i) {
            const int model = sky.scalar<int>();
            if (!result.models.count(model)) throw std::runtime_error("Missing orbital lit model");
            auto& copy = result.sky.lit_models.emplace_back(result.models.at(model));
            const auto size = sky.count(8000000);
            if (size != copy.vertices.size()) throw std::runtime_error("Invalid orbital colour array");
            copy.source_model=model;copy.prelit_shades.resize(size);
            auto& colours=copy.prelit_shades;
            sky.bytes(colours.data(),size);
            for (unsigned v = 0; v < size; ++v) {
                auto& point = copy.vertices[v];
                const float shade = colours[v]/128.f;
                point.r *= shade; point.g *= shade; point.b *= shade;
            }
        }
        for (const auto& region : result.sky.regions)
            for (const auto& parts : region.compounds)
                for (const auto& part : parts)
                    for (const auto& level : part.lods)
                        if (level.variant >= variants) throw std::runtime_error("Unknown orbital lighting variant");
        while (!sky.finished()) {
            const int shape=sky.scalar<int>();
            const auto n=sky.count(8000000);
            if(!result.models.count(shape) || n!=result.models.at(shape).vertices.size())
                throw std::runtime_error("Orbital debris normal count differs from mesh");
            auto& normals=result.sky.debris_normals[shape];
            normals.resize(n);
            sky.bytes(normals.data(),sizeof(normals[0])*n);
        }
        const auto sector_skies = path.parent_path() / "sector-skies.bin";
        if (std::filesystem::exists(sector_skies)) {
            Reader input(sector_skies);
            input.bytes(magic,sizeof magic);
            if (std::memcmp(magic,"GPEDSKY1",8) || input.count(128) != regions)
                throw std::runtime_error("Invalid authored orbital background table");
            const auto variants = input.count(regions);
            if (!variants) throw std::runtime_error("Empty authored orbital background table");
            for (unsigned i=0; i<regions; ++i)
                result.sky.sector_backgrounds.push_back(input.count(variants-1));
            for (unsigned i=0; i<variants; ++i)
                result.sky.backgrounds.push_back({input.mesh(result.textures),input.mesh(result.textures)});
            if (!input.finished()) throw std::runtime_error("Trailing authored orbital background data");
        }
        if (!sky.finished()) throw std::runtime_error("Trailing data after orbital sky");
    }
    const auto collision_path=path.parent_path()/"collision.bin";
    if (std::filesystem::exists(collision_path)) result.collision=load_collision(collision_path);
    const auto hierarchy_path=path.parent_path()/"hierarchy.bin";
    if (std::filesystem::exists(hierarchy_path)) {
        Reader data(hierarchy_path);
        char header[8];data.bytes(header,8);
        if (std::memcmp(header,"WOJHRC1\0",8)) throw std::runtime_error("Invalid hierarchy cache");
        const auto count=data.count(8192);
        for(unsigned i=0;i<count;++i) {
            const auto id=data.count(65535), size=data.count(4096);
            auto& nodes=result.hierarchies[id];
            for(unsigned j=0;j<size;++j) {
                HierarchyNode node{};
                node.name=data.scalar<std::uint32_t>();node.parent=data.scalar<int>();
                if(node.parent < -1 || node.parent>=int(j)) throw std::runtime_error("Invalid hierarchy parent");
                for(auto& v:node.basis) {
                    const int value=data.scalar<int>();
                    if(value < -32768 || value>32767) throw std::runtime_error("Invalid hierarchy matrix");
                    v=std::int16_t(value);
                }
                for(auto& v:node.position) v=data.scalar<int>();
                nodes.push_back(node);
            }
        }
        const auto trees=data.count(8192);
        for(unsigned i=0;i<trees;++i) {
            const auto id=data.count(65535), size=data.count(4096);
            auto& bindings=result.shape_trees[id];
            for(unsigned j=0;j<size;++j) {
                ShapeBinding bind{};
                bind.name=data.scalar<std::uint32_t>();bind.children=data.count(size);
                bind.node=data.scalar<std::uint32_t>();bind.shape=data.count(65535);
                bind.transform=data.scalar<std::uint32_t>();
                if(bind.shape && !result.models.count(bind.shape)) throw std::runtime_error("Missing hierarchy mesh");
                bindings.push_back(bind);
            }
        }
        if(!data.finished()) throw std::runtime_error("Trailing hierarchy cache data");
    }
    const auto urban_sky_path=path.parent_path()/"urban-sky.bin";
    if(std::filesystem::exists(urban_sky_path)) {
        Reader sky(urban_sky_path);
        for(auto& region:result.regions)sky.bytes(region.sky_colour.data(),3);
        if(!sky.finished())throw std::runtime_error("Trailing urban sky cache data");
    }
    const auto flags_path=path.parent_path()/"mesh-flags.bin";
    if(std::filesystem::exists(flags_path)) {
        Reader flags(flags_path);char header[8];flags.bytes(header,8);
        const bool placed=std::memcmp(header,"WOJFLG2\0",8)==0;
        if(!placed && std::memcmp(header,"WOJFLG1\0",8))throw std::runtime_error("Invalid mesh flags cache");
        if(flags.count(8192)!=result.models.size())throw std::runtime_error("Mesh flags model count mismatch");
        for(std::size_t i=0;i<result.models.size();++i) {
            auto model=result.models.find(flags.scalar<std::uint32_t>());
            if(model==result.models.end())throw std::runtime_error("Unknown mesh flags model");
            const auto count=flags.count(16000000);
            if(count*3!=model->second.vertices.size())throw std::runtime_error("Mesh flags size mismatch");
            model->second.face_flags.resize(count);
            flags.bytes(model->second.face_flags.data(),count*sizeof(std::uint16_t));
        }
        if(placed) {
            auto read_flags=[&](WorldMesh& mesh) {
                const auto count=flags.count(16000000);
                if(count*3!=mesh.vertices.size())throw std::runtime_error("Placed mesh flags size mismatch");
                mesh.face_flags.resize(count);flags.bytes(mesh.face_flags.data(),count*sizeof(std::uint16_t));
            };
            if(flags.count(8192)!=result.regions.size())throw std::runtime_error("Mesh flags region count mismatch");
            for(auto& region:result.regions) {
                read_flags(region.geometry);
                if(flags.count(100000)!=region.replacements.size())throw std::runtime_error("Mesh flags replacement count mismatch");
                for(auto& variant:region.replacements)read_flags(variant.geometry);
            }
        }
        if(!flags.finished())throw std::runtime_error("Trailing mesh flags cache data");
    }
    const auto laser_shades_path=path.parent_path()/"laser-shades.bin";
    if(std::filesystem::exists(laser_shades_path)) {
        Reader shades(laser_shades_path);char header[8];shades.bytes(header,8);
        if(std::memcmp(header,"WOJLSH1\0",8))throw std::runtime_error("Invalid laser shades cache");
        const auto count=shades.count(3);
        for(unsigned i=0;i<count;++i) {
            auto model=result.models.find(shades.scalar<std::uint32_t>());
            if(model==result.models.end())throw std::runtime_error("Unknown laser shade model");
            const auto n=shades.count(16000000);
            if(n!=model->second.vertices.size())throw std::runtime_error("Laser shade size mismatch");
            model->second.override_shades.resize(n);
            shades.bytes(model->second.override_shades.data(),n*sizeof(std::int16_t));
        }
        if(!shades.finished())throw std::runtime_error("Trailing laser shade data");
    }
    const auto radii_path=path.parent_path()/"model-radii.bin";
    if(std::filesystem::exists(radii_path)) {
        Reader radii(radii_path);char header[8];radii.bytes(header,8);
        if(std::memcmp(header,"WOJRAD1\0",8))throw std::runtime_error("Invalid model radii cache");
        const auto count=radii.count(8192);
        for(unsigned i=0;i<count;++i) {
            const auto model=radii.scalar<std::uint32_t>();const int radius=radii.scalar<std::int32_t>();
            if(!result.models.count(model) || radius<0 || !result.model_radii.emplace(model,radius).second)
                throw std::runtime_error("Invalid model radius record");
        }
        if(!radii.finished())throw std::runtime_error("Trailing model radii data");
    }
    const auto lighting_path=path.parent_path()/"lighting.bin";
    if(std::filesystem::exists(lighting_path)) {
        Reader light(lighting_path);
        char header[8];light.bytes(header,8);
        if(std::memcmp(header,"WOJLIT1\0",8))throw std::runtime_error("Invalid lighting cache");
        auto normals=[&](WorldMesh& mesh,bool baked) {
            const auto count=light.count(16000000);
            if(count!=mesh.vertices.size())throw std::runtime_error("Lighting mesh size mismatch");
            mesh.normals.resize(count);mesh.baked_light=baked;
            light.bytes(mesh.normals.data(),count*sizeof(mesh.normals[0]));
            for(const auto& n:mesh.normals)if(n[3]<0 || n[3]>2)throw std::runtime_error("Invalid lighting flags");
        };
        if(light.count(8192)!=result.models.size())throw std::runtime_error("Lighting model count mismatch");
        for(std::size_t i=0;i<result.models.size();++i) {
            auto model=result.models.find(light.scalar<std::uint32_t>());
            if(model==result.models.end())throw std::runtime_error("Unknown lighting model");
            normals(model->second,false);
        }
        if(light.count(256)!=result.regions.size())throw std::runtime_error("Lighting region count mismatch");
        for(auto& region:result.regions) {
            normals(region.geometry,true);
            if(light.count(100000)!=region.replacements.size())throw std::runtime_error("Lighting replacement count mismatch");
            for(auto& replacement:region.replacements)normals(replacement.geometry,true);
        }
        if(!light.finished())throw std::runtime_error("Trailing lighting cache data");
    }
    for(auto& variant:result.sky.lit_models) {
        const auto& source=result.models.at(variant.source_model);
        variant.normals=source.normals;variant.face_flags=source.face_flags;
    }
    const auto city_lights_path=path.parent_path()/"city-lights.bin";
    if(std::filesystem::exists(city_lights_path)) {
        Reader input(city_lights_path);char header[8];input.bytes(header,8);
        const bool lamps=std::memcmp(header,"WOJCLT2\0",8)==0;
        result.has_grd_lighting=lamps && result.sky.stars.empty();
        if(!lamps && std::memcmp(header,"WOJCLT1\0",8))throw std::runtime_error("Invalid city light groups");
        auto groups=[&](WorldMesh& mesh) {
            mesh.light_groups.resize(input.count(2000000));
            std::uint32_t end=0;
            for(auto& group:mesh.light_groups) {
                for(auto& v:group.origin)v=input.scalar<std::int32_t>();
                group.first=input.scalar<std::uint32_t>();group.count=input.scalar<std::uint32_t>();
                if(lamps) {
                    group.horizontal_distance=input.scalar<std::uint8_t>()!=0;
                    for(auto& lamp:group.lamps) {
                        lamp.strength=input.scalar<std::uint8_t>();lamp.channel=input.scalar<std::uint8_t>();
                        lamp.colour=input.scalar<std::uint16_t>();
                        for(auto& v:lamp.normal)v=input.scalar<std::int16_t>();
                        mesh.has_city_lamps|=lamp.strength!=0;
                    }
                }
                if(group.first!=end || !group.count || group.count>mesh.vertices.size()-std::min(mesh.vertices.size(),std::size_t(end)))
                    throw std::runtime_error("City light span outside mesh");
                end+=group.count;
            }
            if(end!=mesh.vertices.size())throw std::runtime_error("Incomplete city light groups");
        };
        if(input.count(256)!=result.regions.size())throw std::runtime_error("City light region count mismatch");
        for(auto& region:result.regions) {
            groups(region.geometry);
            if(input.count(100000)!=region.replacements.size())throw std::runtime_error("City light replacement count mismatch");
            for(auto& variant:region.replacements)groups(variant.geometry);
        }
        if(!input.finished())throw std::runtime_error("Trailing city light groups");
        // The map light (docs/SURFACE-SHADING.md#lamps-cache): city-lamps.bin
        // beside it. Read whatever the switches say; only the lamps element
        // uses it. A missing or invalid file never stops the mission: the flat
        // light stays and the renderer logs why when the element is asked for.
        bool city=false;
        for(const auto& region:result.regions)city|=!region.geometry.light_groups.empty();
        const auto lamps_path=path.parent_path()/"city-lamps.bin";
        if(city && !std::filesystem::exists(lamps_path))result.map_light=WorldData::MapLight::missing;
        else if(city) {
            auto clear=[&] {
                auto drop=[](WorldMesh& mesh) {
                    mesh.has_map_lamps=false;mesh.map_lamps.reset();mesh.lamp_indices.clear();
                    for(auto& group:mesh.light_groups){group.lamp_kind=0;group.lamp_first=group.lamp_count=0;}
                };
                for(auto& region:result.regions){drop(region.geometry);for(auto& v:region.replacements)drop(v.geometry);}
            };
            try {
                Reader lamps(lamps_path);char tag[8];lamps.bytes(tag,8);
                if(std::memcmp(tag,"WOJCLT3\0",8))throw std::runtime_error("not a WOJCLT3 city lamp cache");
                if(lamps.count(256)!=result.regions.size())throw std::runtime_error("region count mismatch");
                for(auto& region:result.regions) {
                    auto table=std::make_shared<std::vector<MapLamp>>(lamps.count(65536));
                    for(auto& l:*table) {
                        l.x=lamps.scalar<std::int32_t>();l.y=lamps.scalar<std::int32_t>();l.z=lamps.scalar<std::int32_t>();
                        l.colour=lamps.scalar<std::uint16_t>();l.radius=lamps.scalar<std::uint16_t>();
                        l.owner_x=lamps.scalar<std::int16_t>();l.owner_z=lamps.scalar<std::int16_t>();
                    }
                    auto lists=[&](WorldMesh& mesh) {
                        if(lamps.count(2000000)!=mesh.light_groups.size())throw std::runtime_error("group count mismatch");
                        mesh.map_lamps=table;
                        for(auto& group:mesh.light_groups) {
                            const unsigned kind=lamps.scalar<std::uint8_t>(),n=lamps.scalar<std::uint16_t>();
                            if(kind>2 || (kind==0 && n) || (kind==2 && n!=2))throw std::runtime_error("invalid group record");
                            group.lamp_kind=std::uint8_t(kind);group.lamp_first=std::uint32_t(mesh.lamp_indices.size());group.lamp_count=n;
                            for(unsigned k=0;k<n;++k) {
                                const auto index=lamps.scalar<std::int32_t>();
                                if(index<(kind==2?-1:0) || index>=std::int32_t(table->size()))throw std::runtime_error("lamp index outside the table");
                                mesh.lamp_indices.push_back(index);
                                mesh.has_map_lamps|=index>=0;
                            }
                        }
                    };
                    lists(region.geometry);
                    if(lamps.count(100000)!=region.replacements.size())throw std::runtime_error("replacement count mismatch");
                    for(auto& variant:region.replacements)lists(variant.geometry);
                }
                if(!lamps.finished())throw std::runtime_error("trailing data");
                result.map_light=WorldData::MapLight::ready;
            } catch(const std::exception& e) {
                clear();
                result.map_light=WorldData::MapLight::invalid;result.map_light_error=e.what();
            }
        }
    }
    const auto fragment_path=path.parent_path()/"destruction-parts.bin";
    if(std::filesystem::exists(fragment_path)) {
        Reader parts(fragment_path);char header[8];parts.bytes(header,8);
        if(std::memcmp(header,"WOJFRG1\0",8))throw std::runtime_error("Invalid destruction geometry cache");
        const auto models=parts.count(8192);
        for(unsigned n=0;n<models;++n) {
            const int id=parts.scalar<std::uint32_t>();const auto found=result.models.find(id);
            if(found==result.models.end() || result.fragments.count(id))throw std::runtime_error("Unknown/duplicate destruction model");
            const auto& source=found->second;auto& entries=result.fragments[id];const auto count=parts.count(262);
            for(unsigned j=0;j<count;++j) {
                const int key=parts.scalar<std::uint32_t>();FragmentGeometry part;part.group=parts.scalar<std::uint32_t>();
                if(!part.group || (part.group&~0x6400) || (key>=256 && key!=(0x10000|part.group)))throw std::runtime_error("Invalid destruction part");
                for(auto& v:part.centre)v=parts.scalar<std::int32_t>();
                const auto triangles=parts.count(65535);part.mesh.shape_flags=source.shape_flags;
                for(unsigned k=0;k<triangles;++k) {
                    const auto triangle=parts.scalar<std::uint32_t>();const auto first=std::uint64_t(triangle)*3;
                    if(first+3>source.vertices.size())throw std::runtime_error("Destruction triangle outside model");
                    auto batch=std::find_if(source.batches.begin(),source.batches.end(),[&](const WorldBatch& b){return first>=b.first && first+3<=b.first+b.count;});
                    if(batch==source.batches.end())throw std::runtime_error("Unbatched destruction triangle");
                    auto& mesh=part.mesh;
                    if(mesh.batches.empty() || mesh.batches.back().texture!=batch->texture)mesh.batches.push_back({batch->texture,std::uint32_t(mesh.vertices.size()),0});
                    mesh.batches.back().count+=3;
                    for(unsigned corner=0;corner<3;++corner) {
                        auto v=source.vertices[first+corner];v.x-=part.centre[0];v.y-=part.centre[1];v.z-=part.centre[2];mesh.vertices.push_back(v);
                        if(source.normals.size()==source.vertices.size())mesh.normals.push_back(source.normals[first+corner]);
                    }
                    if(source.face_flags.size()*3==source.vertices.size())mesh.face_flags.push_back(source.face_flags[triangle]);
                }
                if(!entries.emplace(key,std::move(part)).second)throw std::runtime_error("Duplicate destruction part");
            }
        }
        if(!parts.finished())throw std::runtime_error("Trailing destruction geometry");
    }
    // Completed cockpits (cockpit_assets.py, docs/COCKPIT.md). Version 1 caches
    // hold only the first game's Havoc pieces; version 2 tags each part with its
    // cockpit SHP and draw slot.
    const auto cockpit_path=path.parent_path()/"cockpit-completion.bin";
    if(std::filesystem::exists(cockpit_path)) {
        Reader input(cockpit_path);char header[8];input.bytes(header,8);
        const bool version2=!std::memcmp(header,"WOJCKP2\0",8);
        if(!version2 && std::memcmp(header,"WOJCKP1\0",8))throw std::runtime_error("Invalid cockpit completion cache");
        const auto textures=input.count(64);
        for(unsigned i=0;i<textures;++i) {
            const int id=input.scalar<std::int32_t>();
            WorldTexture texture;
            texture.width=input.count(256);texture.height=input.count(256);
            if(id<cockpit_texture_base || !texture.width || !texture.height)throw std::runtime_error("Invalid cockpit completion texture");
            texture.rgba.resize(texture.width*texture.height*4u);
            input.bytes(texture.rgba.data(),texture.rgba.size());
            if(!result.textures.emplace(id,std::move(texture)).second)throw std::runtime_error("Duplicate cockpit completion texture");
        }
        result.cockpit_completion.resize(input.count(16));
        for(auto& part:result.cockpit_completion) {
            part.shape=version2 ? static_cast<int>(input.count(65535)) : 3044;
            if(part.shape!=3044 && part.shape!=3851 && part.shape!=3494 && part.shape!=3658)throw std::runtime_error("Unknown cockpit completion shape");
            part.slot=static_cast<CockpitSlot>(input.count(version2 ? 3 : 1));
            part.source=input.count(65535);
            part.mesh=input.mesh(result.textures);
            const auto normals=input.count(1000000);
            if(normals!=part.mesh.vertices.size())throw std::runtime_error("Cockpit completion lighting size mismatch");
            part.mesh.normals.resize(normals);
            input.bytes(part.mesh.normals.data(),normals*sizeof(part.mesh.normals[0]));
            for(const auto& n:part.mesh.normals)if(n[3]<0 || n[3]>1)throw std::runtime_error("Invalid cockpit completion lighting");
        }
        if(!input.finished())throw std::runtime_error("Trailing cockpit completion data");
    }
    return result;
}

double WorldRegion::ground_at(double x, double z) const {
    const auto column = std::floor((x - ground_x) / 16384.);
    const auto row = std::floor((z - ground_z) / 16384.);
    if (!(column >= 0 && row >= 0 && column < ground_columns && row < ground_rows)) return 0.;
    return ground[static_cast<std::size_t>(row) * ground_columns + static_cast<std::size_t>(column)];
}
} // namespace woj::mission
