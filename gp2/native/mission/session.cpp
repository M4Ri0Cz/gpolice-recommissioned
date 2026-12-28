#include "session.hpp"
#include "debug_tools.hpp"
#include "orbital_hud.hpp"
#include "scripted_asteroid_effects.hpp"
#include "dome_route.hpp"
#include "flight_geometry.hpp"
#include "impact_effects.hpp"
#include "explosive_effects.hpp"
#include "missile_trail.hpp"
#include "attached_effects.hpp"
#include "destruction_effects.hpp"
#include "civilian_effects.hpp"
#include "effect_visibility.hpp"
#include "laser_effects.hpp"
#include "weapon_audio.hpp"
#include "spatial_audio.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <set>
#include <sstream>

namespace woj::mission {
namespace {
Scenario::Bytes read(const std::filesystem::path& file) {
    std::ifstream in(file,std::ios::binary);
    if (!in) throw std::runtime_error("Cannot read " + file.u8string());
    return {std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
}

}
Session::Session(const WorldData& world,const std::filesystem::path& dir,MissionAudio& audio,bool briefing,
                 const CivilianRange& civilians,int sight,display::TrafficDensity density,int difficulty,bool play_entry)
    : source_(load_mission_files(dir)),
      steering_tables_(load_steering_tables(dir/"steering.bin")),
      civilian_config_(AmbientTraffic::load(dir/"ambient-traffic.bin")),
      audio_(audio),world_(world),scene_collision_(world.collision),spawn_(world.spawn),heading_(world.heading) {
    if(difficulty<0 || difficulty>2)throw std::runtime_error("Invalid PAL difficulty");
    play_entry_=play_entry && !source_.cinematic;
    difficulty_=difficulty;assets_dir_=dir;civilian_range_=civilians;civilian_sight_=sight;traffic_density_=density;
    auto brief=read(dir/"briefing.txt");brief_.assign(brief.begin(),brief.end());
    std::ifstream narrative(dir/"debrief.txt",std::ios::binary);debrief_.assign(std::istreambuf_iterator<char>(narrative),{});
    if (!scene_collision_.regions.empty()) collision_.retail=&scene_collision_;
    for (const auto& region:world_.regions) collision_.dome_domains.push_back(region.domain);
    collision_.math_tables=&steering_tables_;
    drawable_residue_.load(dir/"orbital-residue.bin");
    for(const auto& [id,nodes]:world_.hierarchies)drawable_residue_.hierarchy(id,int(nodes.size()));
    for(const auto& [id,nodes]:world_.shape_trees)drawable_residue_.tree(id,int(nodes.size()));
    collision_.ground_height=[this](double x,double z) {
        return collision_.space ? collision_.floor : world_.regions.at(collision_.region).ground_at(x,z);
    };
    if(s1_enabled()) {
        // Match the same campaign identity used by the direct player. Do
        // not inherit the donor's subtitles in an edited/custom mission.
        int story=0;
        if(source_.custom_required<0 && !source_.cinematic) {
            for(const auto& choice:woj::debug::mission_choices()) {
                if(std::string_view(choice.kind)=="story" &&
                   SDL_strncasecmp(source_.title.c_str(),choice.title,SDL_strlen(choice.title))==0) {
                    story=choice.number;
                    break;
                }
            }
        }
        audio_.subtitle_story(story);
    }
    reset(briefing);
    if(s1_enabled() && source_.custom_required<0 && !source_.cinematic)
        for(const auto& m:scenario.radio)audio_.subtitle_message(m.index,m.bank,m.channel);
}
campaign::Performance Session::performance() const {
    campaign::Performance record;record.seconds(scenario.source_clock()/1000);
    for(int half=0;half<2;++half) {
        int total=0,done=0;
        for(int i=half*16;i<(half+1)*16;++i) {
            total+=(scenario.objective_total_mask>>i)&1;
            done+=half==0 && scenario.result==MissionResult::success ? scenario.objective[i]!=ObjectiveState::hidden : scenario.objective[i]==ObjectiveState::complete;
        }
        record.bytes[8+half]=std::uint8_t((total&15)*16+(done&15));
    }
    record.bytes[11]=std::uint8_t(scenario.civilian_kills);record.bytes[12]=std::uint8_t(scenario.enemy_kills);
    record.bytes[13]=flight.statistic_shots?std::uint8_t((flight.statistic_hits*100u)/flight.statistic_shots):0;
    return record;
}
AsteroidPlayer Session::asteroid_player(const steering::Vector& drift) const {
    AsteroidPlayer p;
    p.position=flight_math::fixed(flight.position);
    p.drift=drift;
    p.matrix=flight.corsair.started?flight.corsair.basis:steering::heading_matrix(steering_tables_,heading_);
    p.velocity=flight_math::fixed(flight.velocity,256./1040);
    p.accelerating=flight.corsair.forward_accel!=0;
    p.world=&scene_collision_;
    p.view.eye=p.position;
    p.view.depth_scale=0;
    p.view.far_depth=11763916;
    for(int i=0;i<9;++i) {
        p.view_basis[i]=std::int16_t(int(p.matrix[i])*(i/3==1?11874:16384)>>14);
        p.view.projection[i]=p.view_basis[i]>>2;
    }
    // GameplayView = auto: fragment lifetime and spin follow the displayed
    // Hor+ view, so a fragment seen in a widescreen side area is not removed.
    // A wider [Camera] FOVDegrees widens both axes in the same way.
    if(const double extend=gameplay_extent(),fov=gameplay_fov();extend>1 || fov>1) {
        const double scale=orbital_horizontal_scale(extend*fov);
        if(scale<1)for(int i=0;i<3;++i)p.view.projection[i]=std::int16_t(std::lround(p.view.projection[i]*scale));
        const double vertical=orbital_vertical_scale(fov);
        if(vertical<1)for(int i=3;i<6;++i)p.view.projection[i]=std::int16_t(std::lround(p.view.projection[i]*vertical));
        const auto plane=asteroid_sector_plane(extend*fov);
        p.sector_a=plane.a;p.sector_b=plane.b;
    }
    return p;
}
void Session::enter_region(int id) {
    const auto& region=world_.regions.at(id);
    collision_.region=id;
    panel.world_region=id;
    collision_.domain=region.domain;
    collision_.solids=region.solids;
    if (!region.ground.empty()) collision_.contain_city(region.play_bounds);
}
void Session::reset(bool briefing) {
    scene_collision_.restore_instances();
    enter_region(static_cast<int>(world_.spawn_region));
    collision_.space=!world_.sky.stars.empty();
    if (collision_.space) {
        scene_collision_.prime_debris({});
        collision_.region=scene_collision_.orbital_region(flight_math::fixed(spawn_));
    }
    asteroids_=Asteroids{};
    asteroids_.model_scales=&world_.model_scales;
    flight.spawn(spawn_,heading_);
    std::set<int> profile_types;
    for(int at:decode_program(source_.script).objects) {
        if(mission_word(source_.script,at+4)<0)continue;
        const int kind=source_.script.at(at+9);
        if(kind==1 || kind==3 || kind==4 || kind==15)
            profile_types.insert(mission_word(source_.script,at+64));
    }
    drawable_residue_.reset(collision_.space?int(profile_types.size()):0);
    collision_.drawable_residue=collision_.space?&drawable_residue_:nullptr;
    loading_drawables_=true;
    collision_.spawn_asteroids=[this](int count,const steering::Vector& drift,unsigned& seed) {
        const int before=int(asteroids_.actors.size());
        if(!loading_drawables_)drawable_residue_.invalidate();
        else for(int i=before;i<count;++i)drawable_residue_.asteroid();
        asteroids_.command(steering_tables_,asteroid_player(drift),seed,count);
    };
    collision_.asteroid_death=[this](const MissionActor& actor,const steering::Vector& at,int when,unsigned& seed) {
        auto game_random=[&]{return steering::next_random(seed);};
        auto effect_random=[&]{return steering::next_random(panel.effect_random);};
        const int count=2+game_random()%2;
        const auto occupied=std::count_if(panel.fragments.begin(),panel.fragments.end(),
            [](const auto& f){return !f.primary;});
        scripted_asteroid_effects(panel.effects,flight_math::world_vec(at),when,steering_tables_,
                                  game_random,effect_random,occupied);
        if(actor.steering.type==238)
            asteroids_.spawn_scripted(steering_tables_,asteroid_player(scenario.relative_motion),
                                      seed,count,when,at,actor.asteroid_tint,actor.drawable_scale);
    };
    collision_.asteroid_contact=[this](int id,int clock,steering::Vector center,steering::Vector& velocity) {
        auto p=asteroid_player(scenario.relative_motion);
        p.position=center;p.velocity=velocity;
        asteroids_.touch(steering_tables_,p,id,clock);
        velocity=p.velocity;
    };
    // [Graphics] TrafficDensity, then [Camera] ExtendCivilianRange: more car
    // slots for the wider area.
    auto traffic=civilian_config_;
    traffic.capacity=woj::mission::civilian_capacity(density_capacity(civilian_config_.capacity,traffic_density_),civilian_range_);
    scenario=Scenario(source_.script,source_.objectives,source_.profiles,&collision_,!source_.cinematic,&traffic,difficulty_,play_entry_,source_.custom_required);
    scenario.setCivilianRange(civilian_range_);scenario.setCivilianSight(civilian_sight_);
    loading_drawables_=false;
    scenario.cinematic=source_.cinematic;
    collision_.player_model=scenario.actors.at(scenario.player_id).model;
    initial_player_model_=collision_.player_model;
    collision_.weapon_assets=WeaponAssets::load(assets_dir_/"player-weapons.bin");
    scenario.setSteeringTables(steering_tables_);
    scenario.setFlightWorld(collision_);
    scenario.setModelScales(world_.model_scales);
    flight.set_vehicle(collision_.player_model);
    panel=Panel{};
    rearm();
    engine_pan_=16;
    if(collision_.space) {
        const auto view=scene_view(flight,false,scenario.scriptedView());
        panel.space_dust.advance(steering_tables_,view.eye,view.yaw,view.pitch,view.roll);
    }
    panel.world_region=world_.spawn_region;
    panel.debris=&scene_collision_.debris;
    panel.collision=&scene_collision_;
    panel.asteroids=&asteroids_.actors;
    was_destroyed_.assign(scenario.actors.size(),false);
    panel.screen=briefing?Screen::briefing:Screen::flight;
    panel.briefing=brief_;panel.title=source_.title;
    panel.weapon_names=source_.weapon_names;
    panel.gp1_layout=source_.gp1_hud;
    if(source_.custom_required>=0)panel.custom_debrief=debrief_;
    next_message_=0;radio_fields_=0;pending_.clear();pending_training_.reset();audio_.restart();
    if (briefing) audio_.play("briefing",.94,true);
    const auto& player=scenario.actors.at(scenario.player_id);
    flight.hull=(player.hull*100+player.max_hull-1)/player.max_hull;
}
void Session::set_ammunition(const std::vector<std::pair<int,int>>& slots) {
    for(const auto& [slot,value]:slots)
        if(slot>=0 && slot<int(flight.inventory.slots.size()))flight.inventory.slots[std::size_t(slot)]=value;
    flight.cannon_charge=flight.inventory.slots[flight.inventory.primary];
    flight.seekers=flight.inventory.secondary_amount();
}
std::string Session::demo_identity(bool entry,bool collisions) const {
    std::ostringstream s;
    s<<source_.title<<" | traffic "<<int(traffic_density_)<<" | civilians "<<civilian_range_.suppress<<'/'<<civilian_range_.retain
     <<'/'<<civilian_range_.radius<<" | gameplay view "<<(gameplay_follows_display_?"auto":"4:3");
    // Preserve old Normal demo identities; other difficulty routes must never
    // be mistaken for an interchangeable replay.
    if(difficulty_!=1)s<<" | difficulty "<<difficulty_;
    if(collisions)s<<" | civilian collisions";
    if(entry)s<<" | mission entry";
    return s.str();
}
bool Session::compatible_demo(const std::string& identity) const {
    const bool collisions=identity.find(" | civilian collisions")!=std::string::npos;
    return identity==demo_identity(false,collisions) || identity==demo_identity(true,collisions);
}
void Session::select_demo_entry(const std::string& identity) {
    set_civilian_collisions(identity.find(" | civilian collisions")!=std::string::npos);
    play_entry_=identity==demo_identity(true,collision_.civilian_ship_collisions);
}
void Session::transfer_player() {
    // Story 7, event 22: Remove (6) the Venom player 4, Create (5) Rhino 74,
    // then Rearm (29). The player continues in the new vehicle at its authored
    // spawn; mission statistics carry over.
    const int id=scenario.player_transfer;
    if(id<0)return;
    scenario.player_transfer=-1;
    scenario.adopt_player(id);
    const auto& a=scenario.actors.at(std::size_t(id));
    const unsigned shots=flight.statistic_shots,hits=flight.statistic_hits;
    flight.spawn(a.spawn,a.spawn_yaw);
    flight.statistic_shots=shots;flight.statistic_hits=hits;
    collision_.player_model=a.model;
    // Mount points belong to the vehicle (the importer writes one file per
    // extra player model); missile profiles are shared.
    const auto mounts=assets_dir_/(a.model==initial_player_model_ ? "player-weapons.bin" :
                                   "player-weapons-"+std::to_string(a.model)+".bin");
    if(!std::filesystem::exists(mounts))throw std::runtime_error("Missing handover weapon mounts "+mounts.u8string());
    collision_.weapon_assets=WeaponAssets::load(mounts);
    flight.set_vehicle(a.model);
    if(source_.custom_required>=0) {
        std::ifstream labels(assets_dir_/("weapons-"+std::to_string(a.model)+".txt"));
        panel.weapon_names.clear();
        for(std::string line;std::getline(labels,line);)panel.weapon_names.push_back(line);
        panel.external=false;
        panel.radar={};
    }
    for(std::size_t i=0;i<world_.regions.size();++i) {
        const auto& b=world_.regions[i].play_bounds;
        if(a.spawn.x>=b.min.x && a.spawn.x<=b.max.x && a.spawn.z>=b.min.z && a.spawn.z<=b.max.z) {enter_region(int(i));break;}
    }
}
void Session::rearm() {
    transfer_player();
    for (const auto& row:scenario.pending_rearms) {
        if(row.dock) {
            flight.dock(*row.dock,row.slots.front());
            if(flight.inventory.vehicle==PlayerVehicle::raptor) {
                flight.dock_start=pal_clock(panel.elapsed_fields);
                flight.dock_saved_view=flight.view_mode;
                flight.dock_saved_shell=flight.cockpit_visible;
                flight.view_mode=1;flight.cockpit_visible=false;panel.external=true;
                flight.camera_distance=flight.camera_eased_distance=33000;
                flight.camera_height=1500;flight.camera_tilt=-1000;
                panel.dock_flash_start=flight.dock_start;
            }
            scenario.actors[scenario.player_id].yaw=flight.yaw;
        }
        flight.inventory.rearm(row.slots,row.dock.has_value());
        flight.cannon_charge=flight.inventory.slots[flight.inventory.primary];
        flight.seekers=flight.inventory.secondary_amount();
    }
    scenario.pending_rearms.clear();
    // Squad commands (docs/EARNED-CAMPAIGN.md, 1 December 2026). PAL MAING
    // 80112968, the Havoc/Venom weapon update, gives WINGMAN (slot 13) one
    // round while the player MOB has an escort association (+0x38) and GRND-TM
    // (slot 14) one round while 800b5980 is set; otherwise each is emptied and
    // deselected. Action 50 (800a4f44) sets 800b5980 with the ground-team group
    // at 800b55f0; 800a0630 clears it once no member of that group is active.
    // The other vehicles' weapon updates are not yet verified and are unchanged.
    auto& inv=flight.inventory;
    if(inv.vehicle==PlayerVehicle::havoc || inv.vehicle==PlayerVehicle::venom) {
        if(scenario.ground_team_group>=0 && scenario.live(scenario.ground_team_group)<0)scenario.ground_team_group=-1;
        const bool available[2]={scenario.wingmen>=0,scenario.ground_team_group>=0};
        for(int i=0;i<2;++i) {
            const int slot=13+i;
            inv.slots[slot]=available[i]?1:0;
            if(!available[i] && inv.secondary==slot) {inv.secondary=-1;inv.select_secondary();}
        }
    }
}
void Session::messages() {
    if(scenario.discard_radio_before) {
        pending_.clear();
        next_message_=std::max(next_message_,*scenario.discard_radio_before);
        scenario.discard_radio_before.reset();
    }
    while (next_message_<scenario.messages.size()) {
        const auto& m=scenario.messages[next_message_++];
        if(m.training)pending_training_=m.text;
        else pending_.push_back(m);
    }
    // MAING 800a5290 queues action 57. The presentation poll at 800a9d54
    // waits until the opening letterbox has completely withdrawn. Steering
    // is already enabled after event 2 while the notice is pending.
    const bool letterboxed=scenario.entry_letterbox_open<0 ? scenario.entry!=Scenario::Entry::none :
        int(scenario.source_clock())-scenario.entry_letterbox_open<1000;
    if(pending_training_ && !letterboxed) {
        panel.tutorial=std::move(*pending_training_);pending_training_.reset();
        panel.screen=Screen::training;audio_.pause(true);
    }
    if (radio_fields_>0 && --radio_fields_==0) panel.radio.clear();
    if ((panel.screen==Screen::flight || panel.screen==Screen::result) && !radio_fields_ && !pending_.empty()) {
        const auto m=pending_.front();pending_.pop_front();
        const char* speaker=m.speaker==1?"Wingman":m.speaker==5?"Control":nullptr;
        panel.radio=speaker?"<"+std::string(speaker)+"> "+m.text:m.text;
        panel.radio_speaker=m.speaker;
        const double duration=audio_.play("radio-"+std::to_string(m.index),.94,true);
        radio_fields_=static_cast<int>(std::ceil(50*std::max(2.0,duration)));
    }
}
void Session::update_radar(const SceneView& view) {
    auto& radar=panel.radar;
    const int clock=pal_clock(panel.elapsed_fields);
    radar.advance(steering_tables_,clock);
    constexpr double angle_units=65536./6.283185307179586;
    const int yaw=std::lround(view.yaw*angle_units);
    const int cosine=steering_tables_.cosine(yaw)/4,sine=steering_tables_.sine(yaw)/4;
    const auto eye=flight_math::fixed(view.eye);
    const int height=int(flight.position.y-collision_.ground_height(flight.position.x,flight.position.z));
    const int altitude=std::clamp(height,0,100000)*30/100000;
    radar.altitude=altitude;
    auto route_point=[&](steering::Vector point) {
        const int dest=collision_.urban_region(point);
        if(collision_.retail && dest!=collision_.region) {
            const auto& gates=collision_.retail->gates;
            const int gate=dome_route(gates,collision_.region,dest,int(collision_.dome_domains.size()));
            if(gate>=0)return dome_corridor(gates[gate]);
        }
        return point;
    };
    radar.waypoint_local.reset();
    if(scenario.waypointActor()>=0) {
        auto point=route_point(flight_math::fixed(scenario.waypoint()));
        const auto player=flight_math::fixed(flight.position);
        for(int k=0;k<3;++k)point[k]-=player[k];
        const auto body=player_sight_basis(flight,steering_tables_);
        steering::Vector local{};
        for(int r=0;r<3;++r)for(int k=0;k<3;++k)local[r]+=(std::int64_t(point[k])*body[3*r+k])>>14;
        radar.waypoint_local=local;
    }
    const auto level=stereo_channels(10,15);
    for(const auto& actor:scenario.actors) {
        if(!actor.active || actor.destroyed || actor.id==scenario.player_id || !actor.model)continue;
        const bool air=actor.actor_class==1 || actor.actor_class==3;
        if(!air && actor.actor_class!=4 && actor.actor_class!=5 && actor.actor_class!=6 && actor.actor_class!=15)continue;
        if(air && (actor.profile==1277 || actor.profile==1279) && !(actor.steering.placed_flags&8))continue;
        const auto position=flight_math::fixed(actor.position);
        const int dx=position[0]-eye[0],dz=position[2]-eye[2];
        const auto point=UrbanRadar::project(dx,dz,cosine,sine);
        const bool selected=flight.acquisition.current==actor.id;
        if(!point) {
            if(selected) {
                const auto bearing=route_point(position);
                radar.distant(steering_tables_,int(bearing[0]-flight.position.x),int(bearing[2]-flight.position.z),
                              std::lround(flight.yaw*angle_units),clock);
            }
            continue;
        }
        radar.add(steering_tables_,*point,int(actor.position.y-flight.position.y),altitude,
                  target_classification(actor.actor_class,actor.target_known(),actor.side),air,selected,
                  (scenario.objects[actor.id].flags&16)!=0,actor.actor_class==6);
        if(radar.contacts.back().echo>180)
            audio_.play_stereo("radar",level.left/16320.,level.right/16320.,false,1);
    }
}

// The original's puff at a launch, the Raptor's cannon flame and the shell casings, on this field (restored_effects.hpp).
void Session::restore_effects(unsigned clock) {
    const auto vehicle=flight.inventory.vehicle;
    bool shot=false;
    for(const auto& launch:flight.launches) {
        if(launch_puff_shown(vehicle,launch.effect,launch.type))launch_puff(panel.effects,panel.restored,launch.muzzle,clock);
        if(launch.effect!=WeaponEffect::bullet)continue;
        shot=true;
        shell_casings(panel.effects,panel.restored,vehicle,launch.muzzle,launch.pose,flight_math::fixed(flight.velocity,256./1040),
                      steering_tables_,clock,collision_.space);
    }
    // The cannon's flash, the engines' glow and their plumes (player_jets.hpp).
    if(vehicle==PlayerVehicle::havoc || vehicle==PlayerVehicle::venom) {
        const bool venom=vehicle==PlayerVehicle::venom;
        PlayerJets::Engine e;
        e.drive=flight.gyro_throttle();e.gear=flight.gyro_gear();e.boost=flight.gyro_boosted();e.middle=venom;
        e.pitch=int(std::lround(flight.pitch*65536./6.283185307179586));e.rotor=flight.venom_attitude.rotor;e.rotor_known=venom;
        panel.restored.jets.step(clock,e,shot,collision_.weapon_assets.muzzles[static_cast<unsigned>(Muzzle::cannon)]);
    }
    if(vehicle!=PlayerVehicle::raptor)return;
    // The flame hangs on the drawn gun, not on the mount the shots start from (raptor_gun).
    auto gun=flight.muzzle_now(Muzzle::cannon,collision_);
    const auto& state=panel.restored;
    if((shot || state.fired || (state.burnt && clock-state.last_fire<RAPTOR_SMOKE_CLOCKS)) && flight.raptor.started)
        for(const auto& actor:scenario.actors)if(actor.id==scenario.player_id)
            if(const auto nodes=world_.hierarchies.find(actor.hierarchy);nodes!=world_.hierarchies.end())
                raptor_gun(nodes->second,flight.raptor,steering_tables_,flight.position,gun.muzzle,gun.pose);
    raptor_flame(panel.effects,panel.restored,gun.muzzle,gun.pose,shot,clock);
}
void Session::scene_audio(steering::Vector eye,steering::Vector right) {
    const auto listener=scenario.cinematic ? steering::Vector{} : flight_math::fixed(flight.velocity,256./1040);
    auto update=[&](int id,int profile,EngineEmitter emitter,bool heavy,bool disabled,bool dying,
                    steering::Vector position,steering::Vector velocity) {
        const auto found=source_.profiles.find(profile);
        if(found==source_.profiles.end())return;
        steering::Vector delta{};
        for(int i=0;i<3;++i)delta[i]=position[i]-eye[i];
        const int volume=engine_volume(emitter,heavy,disabled,delta);
        if(volume<0)return;
        const auto& cft=found->second;
        int resource=engine_resource(std::int16_t(mission_half(cft,6)));
        if(!resource)return;
        if(disabled)resource=1222;
        else if(dying)resource=1227;
        const auto level=panned_level(steering_tables_,volume,delta,right);
        const int pitch=engine_pitch(mission_half(cft,4),delta,velocity,listener);
        audio_.scene_loop(id,resource,level.left/16320.,level.right/16320.,pitch/256.);
    };
    for(const auto& actor:scenario.actors) {
        if(!actor.active || (actor.id==scenario.player_id && !scenario.cinematic) ||
           (actor.destroyed && !actor.death_until))continue;
        const bool ground=actor.actor_class==4;
        if(!ground && actor.actor_class!=1 && actor.actor_class!=3)continue;
        const auto& controller=actor.steering;
        const bool heavy=ground ? ((controller.profile_flags>>2)&3)==3 : controller.initial.family!=1;
        update(actor.id,actor.profile,ground ? EngineEmitter::ground : EngineEmitter::aircraft,heavy,
               !ground && actor.disabled,!ground && actor.hull<=0,flight_math::fixed(actor.position),
               flight_math::fixed(actor.velocity,256./1040));
    }
    for(size_t i=0;i<scenario.civilians.slots.size();++i) {
        const auto& slot=scenario.civilians.slots[i];
        if(slot.road.active)update(AmbientTraffic::first_id+int(i),scenario.civilians.profiles[slot.row].cft,
            EngineEmitter::traffic,false,false,false,slot.road.position,slot.road.velocity);
    }
}

void Session::field(unsigned pad,bool restart) {
    // Recorded sequences: Cross confirms and Start pauses, as on the PAL pad.
    const unsigned pressed=pad & ~unsigned(last_pad_);
    PlayerInput in;
    in.pad=pad;
    in.confirm=pressed & 1;
    in.pause=pressed & 8;
    in.restart=restart;
    field(in);
}

void Session::advance_entry(bool skip) {
    using Entry=Scenario::Entry;
    auto& phase=scenario.entry;
    if(phase==Entry::none)return;
    const int now=int(pal_clock(panel.elapsed_fields+1));
    if(phase==Entry::prepared) {
        scenario.activate(1);
        if(scenario.view_mode)phase=Entry::tracking;
        else {
            phase=Entry::chase;
            flight.view_mode=1;
            panel.external=true;
            const bool ground=flight.inventory.vehicle==PlayerVehicle::rhino;
            const double height=collision_.space?15000:flight.position.y-collision_.ground_height(flight.position.x,flight.position.z);
            flight.camera_distance=ground || height>15000?70000:32000;
            flight.camera_height=ground?15000:height>15000?-15000:height>4500?-4500:5000;
            flight.camera_tilt=ground?3500:height>4500?-3500:2500;
            flight.camera_eased_distance=flight.camera_distance;
        }
    }
    if(skip) {
        // The default PAL Square/primary-fire action skips the entry and
        // consumes the press. Cross/forward thrust does not dismiss it.
        scenario.returnPlayerView();
        if(phase==Entry::chase)cycle_player_view(flight,steering_tables_);
        panel.external=false;
        phase=Entry::cockpit;
    }
    if(phase==Entry::tracking && !scenario.view_mode)phase=Entry::cockpit;
    if(phase==Entry::chase) {
        // GAMEGYRO 80116c9c. The opening chase uses its own camera easing.
        flight.camera_height-=flight.camera_height/(now<4000?32:16);
        if(now>=4000) {
            flight.camera_distance-=flight.camera_distance/32;
            flight.camera_tilt-=flight.camera_tilt/32;
        }
        flight.camera_eased_distance=flight.camera_distance;
        if(now>=6400 || (now>=4000 && flight.camera_distance<250)) {
            cycle_player_view(flight,steering_tables_);
            panel.external=false;
            phase=Entry::cockpit;
        }
    }
    // The resident loop clears entry flags at 10500 clocks, then dispatches
    // mode 2 only after the script's camera has released the player.
    if(phase==Entry::cockpit && (skip || scenario.source_clock()>=10500)) {
        phase=Entry::none;
        if(scenario.entry_letterbox_open<0)scenario.entry_letterbox_open=now;
        scenario.activate(2);
    }
}

void Session::field(const PlayerInput& in) {
    ++fields;
    const unsigned pad=in.pad;
    const unsigned pressed=pad & ~last_pad_;last_pad_=pad;
    if (in.restart && (panel.screen==Screen::pause || panel.screen==Screen::result)) {reset(false);return;}
    switch (panel.screen) {
    case Screen::briefing:
        if (in.confirm || in.pause) {panel.screen=Screen::flight;audio_.silence();}
        else audio_.field(-1);
        return;
    case Screen::training:
        if (in.confirm) {panel.screen=Screen::flight;audio_.pause(false);}
        return;
    case Screen::pause:
        if (in.pause || in.back) {panel.screen=Screen::flight;audio_.pause(false);}
        return;
    case Screen::result: messages();audio_.field(-1);return;
    default: break;
    }
    if (in.pause) {panel.screen=Screen::pause;audio_.pause(true);return;}
    const bool entry_skip=scenario.entry!=Scenario::Entry::none && (pressed&2);
    advance_entry(entry_skip);
    const bool entering=scenario.entry!=Scenario::Entry::none || entry_skip;
    const int dock_age=int(pal_clock(panel.elapsed_fields+1))-flight.dock_start;
    if(flight.dock_start>=0 && (dock_age>=6500 || (pressed&0x8000))) {
        flight.dock_start=-1;
        flight.view_mode=flight.dock_saved_view;flight.cockpit_visible=flight.dock_saved_shell;
        panel.external=flight.view_mode!=2;
        // GAMERAPT restores the preset for the saved view on the release field.
        flight.camera_height=flight.view_mode==1?1000:flight.view_mode==5?0:200;
        flight.camera_distance=flight.view_mode==1?10000:0;
        flight.camera_eased_distance=0;
        flight.camera_tilt=flight.view_mode==1?2048:0;
        if(flight.view_mode==5)place_flyby(flight,steering_tables_,true);
        if(dock_age>=6500)panel.dock_flash_start=pal_clock(panel.elapsed_fields+1);
    }
    if ((pressed & 4) && !entering && !scenario.cinematic && flight.dock_start<0) {
        cycle_player_view(flight,steering_tables_);
        panel.external=flight.view_mode!=2;
    }
    if(scenario.entry!=Scenario::Entry::chase)advance_player_view(flight,steering_tables_);
    if(flight.dock_start>=0) {
        flight.camera_distance=flight.camera_eased_distance=33000;
        flight.camera_height=1500;flight.camera_tilt=-1000;
    }
    flight.raptor.draw_cockpit=flight.cockpit_visible;
    auto bit=[&](int n){return int((pad>>n)&1);};
    FlightInput input;
    input.raw_pad=pad;
    input.thrust=bit(0)-bit(9);input.pitch=bit(5)-bit(4);
    input.yaw=bit(7)-bit(6);input.strafe=bit(13)-bit(12);input.lift=bit(10) || (bit(12) && bit(13));
    input.primary_fire=bit(1);input.secondary_fire=bit(8);input.next_weapon=pressed & (1u<<11);
    input.previous_weapon=in.previous_weapon;
    input.hover_down=in.hover_down;
    input.look_yaw=in.look_yaw;input.look_pitch=in.look_pitch;
    if(flight.dock_start>=0 || entering)input={};
    if ((input.next_weapon || input.previous_weapon) && !source_.cinematic) audio_.play("select",.5);
    ++panel.elapsed_fields;
    if(!collision_.space && panel.elapsed_fields%2==0)panel.city_lamps.advance(pal_clock(panel.elapsed_fields));
    collision_.external_view=panel.external;
    collision_.view_shake_yaw=panel.camera_shake.yaw;
    collision_.view_shake_pitch=panel.camera_shake.pitch;
    collision_.targets.clear();
    for (const auto& a:scenario.actors)
        if (a.active && !a.destroyed && a.id!=scenario.player_id && a.model && a.radius>0)
            collision_.targets.push_back({a.id,a.position,a.radius,a.hostile,
                                          a.collision_half,a.velocity,a.collision_class,
                                          (a.actor_class==1 || a.actor_class==3) &&
                                          (a.profile==1277 || a.profile==1279) && !(a.steering.placed_flags&8),
                                          world_.model_radii.count(a.model)?a.model:0,a.drawable_scale,
                                          target_classification(a.actor_class,a.target_known(),a.side),orbital_target_depth(a.actor_class),a.arn_collision});
    for(std::size_t i=0;i<scenario.civilians.slots.size();++i) {
        const auto& s=scenario.civilians.slots[i];
        if(!s.road.active)continue;
        const auto& profile=scenario.civilians.profiles[s.row];
        collision_.targets.push_back({AmbientTraffic::first_id+int(i),flight_math::world_vec(s.road.position),
            double(*std::max_element(profile.half.begin(),profile.half.end())),false,
            flight_math::world_vec(profile.half),flight_math::world_vec(s.road.velocity,1040./256),unsigned(profile.contact),false,
            world_.model_radii.count(s.model)?s.model:0});
        collision_.targets.back().ambient_civilian=true;
    }
    // AsterAI never registers with the source target list. Keep physical contact
    // and blast targets, but exclude these objects from weapon acquisition.
    for(const auto& a:asteroids_.actors) {
        const auto half=double(a.half);
        collision_.targets.push_back({a.id,flight_math::world_vec(a.position),half,false,{half,half,half},
                                      flight_math::world_vec(a.velocity,1040./256),0x40000,true,
                                      world_.model_radii.count(a.model)?a.model:0,a.scale});
    }
    const int prior_burst=flight.armament.burst;
    collision_.relative_motion=scenario.relative_motion;
    auto& player=scenario.actors.at(scenario.player_id);
    collision_.player_target={player.id,flight.position,player.radius,false,
                              player.collision_half,flight.velocity,player.collision_class};
    {
        // Reconstruct the prior field's view before either player or projectiles
        // advance. This also runs in route/headless modes without Renderer::frame.
        const auto scripted=scenario.scriptedView();
        const auto view=scene_view(flight,panel.external,scripted,panel.camera_shake.yaw,panel.camera_shake.pitch);
        constexpr double angle=65536./6.283185307179586;
        const auto pose=scripted?scripted->basis:steering::body_matrix(steering_tables_,
            std::lround(-view.roll*angle),std::lround(-view.pitch*angle),std::lround(view.yaw*angle));
        const auto visible=effect_view(flight_math::fixed(view.eye),pose,collision_.space);
        collision_.effect_visible=[this,visible](Vec3 position,int model,int scale) {
            const auto found=world_.model_radii.find(model);
            const int radius=found==world_.model_radii.end()?0:int(std::int64_t(found->second)*scale/256);
            return visible.visible(flight_math::fixed(position),radius);
        };
        // Widescreen side areas: the same camera sample through the Hor+
        // presentation view, true only where the original view rejected the
        // drawable. Absent at 4:3, so original behavior is untouched there.
        if(presentation_extent_>1 || presentation_fov()>1) {
            const auto wide=effect_view(flight_math::fixed(view.eye),pose,collision_.space,presentation_extent_,presentation_fov());
            collision_.wide_visible=[this,visible,wide](Vec3 position,int model,int scale) {
                const auto found=world_.model_radii.find(model);
                const int radius=found==world_.model_radii.end()?0:int(std::int64_t(found->second)*scale/256);
                const auto at=flight_math::fixed(position);
                return !visible.visible(at,radius) && wide.visible(at,radius);
            };
        } else collision_.wide_visible=nullptr;
        // Gameplay view for acquisition and scans: the original view, or the
        // displayed one with GameplayView = auto (docs/DISPLAY.md).
        collision_.gameplay_extent=gameplay_extent();
        collision_.gameplay_fov=gameplay_fov();
        if(collision_.gameplay_extent>1 || collision_.gameplay_fov>1) {
            const auto shown=effect_view(flight_math::fixed(view.eye),pose,collision_.space,collision_.gameplay_extent,collision_.gameplay_fov);
            collision_.target_visible=[this,shown](Vec3 position,int model,int scale) {
                const auto found=world_.model_radii.find(model);
                const int radius=found==world_.model_radii.end()?0:int(std::int64_t(found->second)*scale/256);
                return shown.visible(flight_math::fixed(position),radius);
            };
        } else collision_.target_visible=nullptr;
        scenario.setCivilianSpawnCone(civilian_spawn_cone(collision_.gameplay_extent,collision_.gameplay_fov));
        scenario.setCivilianRange(civilian_range_);scenario.setCivilianSight(civilian_sight_);
    }
    // Attached flicker (8005e120) and nonzero-radius orbits (8005e7ac)
    // read their parent's preceding drawable flag. Both families share the
    // same camera sample, even if their owner moves during this field.
    std::vector<bool> parent_visible(scenario.actors.size()),wide_parent(scenario.actors.size());
    for(const auto& parent:scenario.actors)
        if(parent.model && (parent.active || (parent.destroyed && !was_destroyed_[parent.id]))) {
            parent_visible[parent.id]=collision_.effect_visible(parent.position,parent.model,parent.drawable_scale);
            wide_parent[parent.id]=collision_.wide_visible &&
                collision_.wide_visible(parent.position,parent.model,parent.drawable_scale);
        }
    const bool flown=!scenario.cinematic;
    if (flown) flight.step(.02,input,collision_);
    panel.camera_shake.advance([&]{return steering::next_random(panel.effect_random);},!scenario.cinematic);
    // Presentation-only shake for Hor+ side-area breakups, with its own sequence.
    panel.wide_shake.advance([&]{return steering::next_random(panel.wide_random);},!scenario.cinematic);
    for(const auto& request:flight.armament.requests)
        if(request.effect==WeaponEffect::wingman || request.effect==WeaponEffect::ground_team)
            scenario.playerCommand(request.effect,request.target);
    player.hull=std::max(0,player.hull-flight.contact_damage);
    for(const auto& contact:flight.civilian_contacts) {
        auto& slot=scenario.civilians.slots.at(contact.id-AmbientTraffic::first_id);
        slot.player_contact_due=int(scenario.source_clock())+contact.offset;
        slot.player_contact_velocity=contact.velocity;
    }
    for (int id:flight.contacts) {
        if(id>=Asteroids::first_id)continue;
        scenario.collide(id,scenario.player_id);
        scenario.collide(scenario.player_id,id);
    }
    for (const auto& hit:flight.hits) {
        const int damage=player_weapon_damage(hit.damage,hit.weapon==FlightWeapon::epp,difficulty_);
        if(hit.actor_id>=Asteroids::first_id) {
            if(asteroids_.damage(steering_tables_,asteroid_player(scenario.relative_motion),scenario.randomState(),hit.actor_id,damage))
                scenario.playerKill(1);
        }
        else if(hit.actor_id>=AmbientTraffic::first_id)scenario.damageCivilian(hit.actor_id,damage,true,hit.weapon,hit.blast_damage,hit.blast_origin);
        else scenario.damage(hit.actor_id,damage,-1,hit.weapon==FlightWeapon::epp);
    }
    panel.tracked=flight.aimed_actor;
    auto& scan=panel.target_scan;
    scan.begin(collision_.space);
    scan.remove_missing(flight.target_projections());
    const int hud_clock=pal_clock(panel.elapsed_fields);
    const int hud_elapsed=hud_clock-pal_clock(panel.elapsed_fields-1);
    for(const auto& target:flight.target_projections()) {
        const bool mission_actor=target.id>=0 && std::size_t(target.id)<scenario.actors.size();
        scan.visit(target,!mission_actor || scenario.actors[target.id].target_known(),
                   panel.tracked,collision_.space,hud_elapsed,flight.reticle_x,flight.reticle_y);
        if(scan.completed>=0){scenario.identify(scan.completed);scan.completed=-1;}
    }
    panel.scan=scan.actor<0?0:(5000-scan.remaining)/5000.;
    if(panel.tracked>=0 && std::size_t(panel.tracked)<scenario.actors.size()) {
        const auto& target=scenario.actors[panel.tracked];
        const auto vehicle=flight.inventory.vehicle;
        const int epp_slot=vehicle==PlayerVehicle::corsair?5:vehicle==PlayerVehicle::raptor?6:
                           vehicle==PlayerVehicle::rhino?-1:4;
        const bool resistance=epp_slot>=0 && flight.inventory.secondary==epp_slot &&
                              (target.actor_class==1 || target.actor_class==3 || target.actor_class==15);
        panel.target_hit.sample(resistance?target.epp_resistance:target.hull,target.max_hull,hud_clock);
    }
    const auto view=scenario.scriptedView();
    if (collision_.space) {
        const auto position=flight_math::fixed(flight.position);
        collision_.region=scene_collision_.orbital_region(position);
        asteroids_.step(steering_tables_,asteroid_player(scenario.relative_motion),scenario.randomState(),flight.collision_clock);
        scene_collision_.step_debris(steering_tables_,position,scenario.orbital_asteroids[1],scenario.randomState());
        // The AI's drawable classification (cadence, crash visibility) uses the
        // gameplay view: original, or displayed Hor+ with GameplayView = auto.
        const double extend=gameplay_extent(),fov=gameplay_fov();
        if(view)scenario.setOrbitalView(view->basis,flight_math::fixed(view->eye),extend,fov);
        else if(panel.external) {
            const auto camera=player_camera(flight,true);
            constexpr double angle=65536./6.283185307179586;
            const auto pose=steering::body_matrix(steering_tables_,std::lround(-camera.roll*angle),
                std::lround(-camera.pitch*angle),std::lround(camera.yaw*angle));
            scenario.setOrbitalView(pose,flight_math::fixed(camera.eye),extend,fov);
        } else scenario.setOrbitalView(flight.corsair.basis,position,extend,fov);
    } else if (!world_.regions.at(collision_.region).ground.empty()) {
        const int next=scene_collision_.cross_gate(collision_.region,flight_math::fixed(flight.position));
        if (next!=collision_.region) enter_region(next);
        // AI drawable flags and cadence: gameplay view (13107 is the original).
        const int horizontal=urban_horizontal_scale(gameplay_extent()*gameplay_fov()),vertical=urban_vertical_scale(gameplay_fov());
        if(view) {
            steering::Matrix camera;
            for(int i=0;i<3;++i) for(int j=0;j<3;++j) camera[3*i+j]=view->basis[3*j+i];
            scenario.setSteeringView(steering::projected_view(flight_math::fixed(view->eye),camera,
                                                              {horizontal,vertical,8388},110000,0));
        } else scenario.setSteeringView(steering::urban_view(steering_tables_,flight,panel.external,
                                                             panel.camera_shake.yaw,panel.camera_shake.pitch,horizontal,vertical));
    }
    drawable_residue_.seal_heap();
    // Gameplay introduces projectile/debris constructors beyond the qualified
    // startup pool. Existing cinematic slots survive until an allocation or
    // retirement outside the modeled constructor paths is observed.
    if(!scenario.cinematic || !flight.projectiles.empty() || !scenario.rounds().empty())
        drawable_residue_.invalidate();
    if(!scenario.cinematic)player.yaw=flight.yaw;
    scenario.tick(.02,flight.position,&collision_,radio_fields_>0 || !pending_.empty());
    if(collision_.space)for(auto& a:scenario.actors) {
        if(!a.active || !a.asteroid_tint || !(parent_visible[a.id] || wide_parent[a.id]))continue;
        const int now=int(scenario.source_clock()),delta=now-a.asteroid_angle_clock;
        a.asteroid_angles[0]=std::uint16_t(a.asteroid_angles[0]+delta*a.asteroid_spin[0]);
        a.asteroid_angles[2]=std::uint16_t(a.asteroid_angles[2]+delta*a.asteroid_spin[1]);
        a.asteroid_pose=steering::euler(steering_tables_,a.asteroid_angles[2],a.asteroid_angles[0],a.asteroid_angles[1]);
        a.asteroid_angle_clock=now;
    }
    if(!scenario.roundLaunches().empty())drawable_residue_.invalidate();
    if (scenario.cinematic) {
        flight.position=player.position;
        flight.yaw=player.yaw;
        flight.velocity=player.velocity;
    }
    const auto listener=scenario.scriptedView();
    const auto view_at_end=scene_view(flight,panel.external,listener,panel.camera_shake.yaw,panel.camera_shake.pitch);
    if(collision_.space)
        panel.space_dust.advance(steering_tables_,view_at_end.eye,view_at_end.yaw,view_at_end.pitch,view_at_end.roll);
    constexpr double to_angle=65536./6.283185307179586;
    const auto basis=listener?listener->basis:steering::body_matrix(steering_tables_,
        std::lround(-view_at_end.roll*to_angle),std::lround(-view_at_end.pitch*to_angle),
        std::lround(view_at_end.yaw*to_angle));
    const auto listener_position=flight_math::fixed(view_at_end.eye);
    const steering::Vector right={basis[0],basis[1],basis[2]};
    if(!source_.cinematic && flight.inventory.vehicle!=PlayerVehicle::raptor) {
        const int view=listener ? 1 : flight.view_mode;
        const auto sound=flight.engine_setting(view,!audio_.player_engine_running());
        auto level=stereo_channels(sound.volume,engine_pan_);
        if(sound.positional) {
            const auto position=flight_math::fixed(flight.position);
            steering::Vector delta{};
            for(int i=0;i<3;++i)delta[i]=position[i]-listener_position[i];
            engine_pan_=sound_pan(steering_tables_,delta,right);
            level=spatial_level(steering_tables_,sound.volume,position,listener_position,right);
        }
        audio_.player_engine(level.left/16320.,level.right/16320.,sound.pitch/256.);
    }
    if(!source_.cinematic && flight.inventory.vehicle==PlayerVehicle::raptor) {
        if(flight.raptor.servo_pitch) {
            const auto level=stereo_channels(40,15);
            audio_.raptor_servo(level.left/16320.,level.right/16320.,flight.raptor.servo_pitch/256.,flight.raptor.servo_restart);
        }
        if(flight.raptor.landing_sound) {
            const auto level=stereo_channels(128,15);
            audio_.play_stereo("weapon-1246",level.left/16320.,level.right/16320.,false,1);
        }
        const auto& step=flight.raptor.gait_sound;
        if(step.resource) {
            const auto level=stereo_channels(step.volume,step.pan);
            audio_.play_stereo("weapon-"+std::to_string(step.resource),level.left/16320.,
                               level.right/16320.,false,step.pitch/256.);
        }
    }
    if(!collision_.space && !source_.cinematic)update_radar(view_at_end);
    scene_audio(listener_position,{basis[0],basis[1],basis[2]});
    auto play_at=[&](WeaponSound sound,Vec3 position) {
        if(!sound.resource)return;
        const auto level=spatial_level(steering_tables_,sound.volume,flight_math::fixed(position),
                                      listener_position,{basis[0],basis[1],basis[2]});
        if(level.left || level.right)audio_.play_stereo("weapon-"+std::to_string(sound.resource),
            level.left/16320.,level.right/16320.,false,sound.pitch/256.);
    };
    if(!source_.cinematic) {
        std::vector<WeaponSound> played;
        for(const auto& request:flight.armament.requests) {
            for(const auto sound:launch_weapon_sounds(flight.inventory.vehicle,request,prior_burst==0)) {
                if(std::none_of(played.begin(),played.end(),[&](WeaponSound a){return a.resource==sound.resource && a.volume==sound.volume && a.pitch==sound.pitch;})) {
                    play_at(sound,flight.position);played.push_back(sound);
                }
            }
        }
    }
    const unsigned effect_clock=pal_clock(panel.elapsed_fields);
    // Effects = low: mark what each weapon builder adds (docs/WEAPON-EFFECTS.md).
    auto weapon_fx=[&](std::vector<MeshEffect>& list,std::size_t first,WeaponFx kind) {
        for(auto n=first;n<list.size();++n){list[n].weapon_fx=kind;list[n].fx_serial=++panel.fx_serial;}
    };
    for(const auto& launch:scenario.roundLaunches()) {
        play_at(npc_launch_sound(launch.weapon,launch.collision_class,launch.turret,launch.special_cannon),launch.position);
        const auto first=panel.effects.size();
        npc_muzzle_flash(panel.effects,launch.weapon,launch.turret,launch.position,launch.muzzle_velocity,
                         std::min(effect_clock,unsigned(std::max(0,launch.clock))));
        weapon_fx(panel.effects,first,WeaponFx::muzzle);
    }
    if(flown)restore_effects(effect_clock);
    for(const auto& actor:scenario.actors) {
        if(!actor.active || (actor.destroyed && !actor.death_until)) {panel.craft_glow_scales.erase(actor.id);continue;}
        if(actor.id==scenario.player_id && !scenario.cinematic)continue;
        for(int slot=0;slot<4 && (actor.special_effects[slot]&31);++slot) {
            const auto glow=craft_glow(actor.special_effects[slot],slot);
            if(!glow.model)continue;
            auto& scale=panel.craft_glow_scales[actor.id][slot];
            const bool shown=parent_visible[actor.id] || wide_parent[actor.id];
            if(glow.blank_start>=0) {
                const int start=actor.actor_class==4?actor.ground_spawn_clock+actor.ground_wake_delay:
                    std::max(0,actor.steering.activation_clock);
                const int age=int(effect_clock)-start;
                if(age<0)scale=0;
                else if(shown || !scale)scale=glow.beacon_scale(shown?age:0,scale);
            } else if(parent_visible[actor.id]) {
                panel.effect_random=panel.effect_random*12345u+1u;
                scale=glow.scale(panel.effect_random&32767);
            } else if(wide_parent[actor.id]) {
                panel.wide_random=panel.wide_random*12345u+1u;
                scale=glow.scale(panel.wide_random&32767);
            } else if(!scale)scale=glow.minimum;
        }
    }
    update_mesh_effects(panel.effects,effect_clock,&steering_tables_);
    update_mesh_effects(panel.wide_effects,effect_clock,&steering_tables_);
    const auto wide_mark=panel.wide_effects.size()+panel.wide_fragments.size();
    // Fragment motion (spin and gravity) runs while drawn; Hor+ side areas count
    // as drawn. Side-area debris uses its own lists and random sequence.
    auto shown=[&](const Fragment& f) {
        return !collision_.effect_visible || collision_.effect_visible(f.origin(),f.model,256) ||
               (collision_.wide_visible && collision_.wide_visible(f.origin(),f.model,256));
    };
    auto advance_fragments=[&](std::vector<Fragment>& fragments,std::vector<MeshEffect>& effects,
                               std::vector<TransientLight>& lights,unsigned& random_state) {
    std::vector<Fragment> next_fragments;
    int live_polygons=int(std::count_if(fragments.begin(),fragments.end(),[&](const auto& f){return !f.primary && f.deadline>int(effect_clock);}));
    for(auto fragment:fragments) {
        const bool visible=shown(fragment);
        const int when=std::min(int(effect_clock),fragment.deadline);
        if(int(effect_clock)<fragment.deadline) {
            advance_fragment(fragment,steering_tables_,when,visible);
            // Original gravity mode2 ends a large-blast car shell when it
            // returns to its launch height; this is not a world collider.
            if(fragment.return_breakup && visible && fragment.position[1]<=fragment.return_height) {
                fragment.velocity[1]=fragment.return_velocity/2;fragment.deadline=when;
            } else {next_fragments.push_back(fragment);continue;}
        }
        // Scheduler callbacks query position at the deadline, retaining the
        // orientation/velocity produced by the previous effect update.
        steering::advance_position(fragment.position,fragment.fraction,fragment.velocity,when-fragment.last_motion);
        if(fragment.primary) {
            auto inherited=fragment.velocity;for(auto& v:inherited)v*=2;
            const int budgeted=int(std::count_if(effects.begin(),effects.end(),[](const auto& e){return e.budgeted;}))+live_polygons;
            const auto before=next_fragments.size();
            launch_fragment_model(next_fragments,world_,steering_tables_,fragment.model,fragment.position,
                fragment.basis,fragment.position,inherited,when,random_state,fragment.group,budgeted,
                fragment.whole?FragmentLaunchProfile{2400,2400,49152,false}:aircraft_fragment_profile(14,fragment.space));
            live_polygons+=int(next_fragments.size()-before);
            auto random=[&]{return steering::next_random(random_state);};
            radial_smoke_effects(effects,fragment.origin(),{16384,0,0,0,0,-16384,0,16384,0},
                when,50,steering_tables_,fragment.space,random,live_polygons);
            destruction_sheets(effects,fragment.origin(),fragment.velocity,when,live_polygons);
            fragment_secondary_effects(effects,fragment.origin(),fragment.velocity,when,random_state);
            lights.push_back({fragment.origin(),unsigned(when),1200});
            impact_sparks(effects,fragment.origin(),inherited,1,when,random_state,fragment.space,live_polygons);
            play_at({1224,255,256},fragment.origin());
            if(fragment.whole && visible) {
                const auto eye=flight_math::fixed(view_at_end.eye);
                auto& shake=(&fragments==&panel.wide_fragments)?panel.wide_shake:panel.camera_shake;
                shake.trigger(100,std::abs(fragment.position[0]-eye[0])+std::abs(fragment.position[1]-eye[1])+std::abs(fragment.position[2]-eye[2]));
            }
        }
    }
    fragments=std::move(next_fragments);
    };
    advance_fragments(panel.fragments,panel.effects,panel.lights,panel.effect_random);
    advance_fragments(panel.wide_fragments,panel.wide_effects,panel.wide_lights,panel.wide_random);
    panel.effects.erase(std::remove_if(panel.effects.begin(),panel.effects.end(),[&](MeshEffect& effect) {
        if(effect.orbit_actor<0)return false;
        if(std::size_t(effect.orbit_actor)>=scenario.actors.size())return true;
        const auto& actor=scenario.actors[effect.orbit_actor];
        if(!actor.active)return true;
        advance_attached_effect(effect,effect_clock,actor.position,parent_visible[actor.id] || wide_parent[actor.id],steering_tables_);
        return false;
    }),panel.effects.end());
    std::vector<std::pair<Vec3,Vec3>> scorched;   // where a BBQ-BOMB's flames leave a mark: place, normal
    for(const auto& emission:flight.emissions) {
        // Hor+ side-area trails go to the presentation-only list.
        auto& effects=emission.wide?panel.wide_effects:panel.effects;
        const auto& v=emission.velocity;
        const auto first=effects.size();
        const std::array<int,3> raw_velocity{int(std::lround(v.x*256/1040)),int(std::lround(v.y*256/1040)),int(std::lround(v.z*256/1040))};
        if(emission.weapon==FlightWeapon::epp)epp_trail_effects(effects,emission.position,raw_velocity,
            emission.type,effect_clock+emission.clock_offset,emission.wide?panel.wide_random:panel.effect_random);
        else if(emission.weapon==FlightWeapon::missile)missile_trail_effects(effects,emission.type,
            emission.position,emission.previous,raw_velocity,emission.age_clock,emission.raw_speed,
            effect_clock+emission.clock_offset,steering_tables_);
        if(emission.weapon==FlightWeapon::missile)weapon_fx(effects,first,WeaponFx::trail);
        // The EPP's blue glows; the BBQ-BOMB's puffs in flight and, on a
        // surface, its flames with the plane they burn on.
        if(emission.weapon==FlightWeapon::epp)weapon_fx(effects,first,emission.type==0?WeaponFx::epp:WeaponFx::bbq);
        if(emission.weapon==FlightWeapon::epp && emission.flame_pair && effects.size()>first) {
            const auto& n=emission.surface_normal;const auto& at=emission.surface_at;
            Vec3 foot=emission.position;
            const double off=(foot.x-at.x)*n.x+(foot.y-at.y)*n.y+(foot.z-at.z)*n.z;
            foot={foot.x-n.x*off,foot.y-n.y*off,foot.z-n.z*off};
            for(auto k=first;k<effects.size();++k) {
                auto& e=effects[k];
                e.contact=foot;e.contact_normal=n;
                // Low and medium: the renderer finds the street or wall behind the foot (blast_at).
                e.surface_blast=true;e.surface_from=foot;e.surface_normal=n;e.surface_key=effects[first].fx_serial;
                e.fx_shot=emission.fx_number;e.fx_flame=(emission.flame_pair-1)*2+std::uint32_t(k-first);
            }
            // A missile-size scorch under every twelfth flame (six pairs), five at most a bomb, in a city.
            if(emission.flame_pair%6==1 && emission.flame_pair<=25 && world_.sky.stars.empty())scorched.push_back({foot,n});
        }
        for(auto n=first;n<effects.size();++n)effects[n].advance(effect_clock);
    }
    auto epp=[&](const FlightImpact& impact) {
        if(impact.weapon==FlightWeapon::epp && (impact.type==0 || impact.type==1) && !impact.expired && impact.actor_id>=0 && std::size_t(impact.actor_id)<scenario.actors.size()) {
            const auto& actor=scenario.actors[impact.actor_id];const auto radius=world_.model_radii.find(actor.model);
            if(actor.active && actor.max_hull>0 && (impact.type==1 || !(actor.collision_class&0x8100f001u)) && radius!=world_.model_radii.end()) {
                auto random=[&]{panel.effect_random=panel.effect_random*12345u+1u;return panel.effect_random&32767;};
                epp_orbit_effects(panel.effects,actor.id,actor.position,radius->second,effect_clock,random,impact.type==1);
            }
        }
        const auto first=panel.effects.size();
        epp_contact_effects(panel.effects,impact,effect_clock,panel.effect_random,!world_.sky.stars.empty());
        // Effects = low and medium: the haze, the pulse and what the hit throws; the spokes (SHP 5092) stay untagged.
        for(auto k=first;k<panel.effects.size();++k)if(panel.effects[k].model!=5092) {
            panel.effects[k].weapon_fx=WeaponFx::epp;panel.effects[k].fx_serial=++panel.fx_serial;
        }
        if(impact.weapon!=FlightWeapon::epp || impact.expired || impact.pulse || impact.type>1)return;
        const auto& n=impact.normal;const bool surface=impact.actor_id<0;
        if(impact.type==1 && !surface)return;   // it goes through a craft and burns on
        EnergyContact c;c.at=impact.position;c.normal=n;c.clock=effect_clock;c.serial=++panel.energy_serial;
        c.kind=impact.type==1?EnergyContact::splash:surface?EnergyContact::wall:EnergyContact::craft;
        if(!(n.x || n.y || n.z)) {
            const auto& v=impact.velocity;const double speed=std::sqrt(v.x*v.x+v.y*v.y+v.z*v.z);
            if(speed>0)c.normal={-v.x/speed,-v.y/speed,-v.z/speed};
        }
        if(c.kind==EnergyContact::wall && epp_burn_new(panel.energy_contacts,c.at,effect_clock)) {
            c.burn=true;c.burn_until=effect_clock+EPP_BURN_CLOCKS;
        }
        panel.energy_contacts.push_back(c);
    };
    panel.energy_contacts.erase(std::remove_if(panel.energy_contacts.begin(),panel.energy_contacts.end(),[&](const EnergyContact& c){
        return effect_clock-c.clock>2000 && c.burn_until<=effect_clock;}),panel.energy_contacts.end());
    const auto energy_first=panel.energy_serial;
    for(const auto& impact:flight.impacts)epp(impact);
    for(const auto& impact:scenario.impacts())epp(impact);
    // Bullet holes and burn marks (surface_marks.hpp, docs/MARKS-DESIGN.md):
    // one per world contact, whether or not its effect is drawn. Presentation
    // only; the renderer lays them at Effects = low and medium.
    // Bullet holes and burn marks (docs/MARKS-DESIGN.md): world contacts only,
    // presentation only. `scatter`: how far across the surface the hit's light
    // was moved from the contact (a cannon round's spike).
    auto leave_mark=[&](const FlightImpact& impact,std::uint8_t kind,Vec3 scatter={},float reach=0) {
        if(impact.expired || impact.actor_id>=0 || !(impact.normal.x || impact.normal.y || impact.normal.z))return;
        MarkHit hit;hit.kind=kind;hit.type=std::uint8_t(impact.type);hit.reach=reach;
        hit.position[0]=impact.position.x;hit.position[1]=impact.position.y;hit.position[2]=impact.position.z;
        hit.scatter[0]=float(scatter.x);hit.scatter[1]=float(scatter.y);hit.scatter[2]=float(scatter.z);
        hit.normal[0]=float(impact.normal.x);hit.normal[1]=float(impact.normal.y);hit.normal[2]=float(impact.normal.z);
        hit.path[0]=float(impact.velocity.x);hit.path[1]=float(impact.velocity.y);hit.path[2]=float(impact.velocity.z);
        hit.serial=++panel.mark_serial;
        panel.marks.push_back(hit);
        if(panel.marks.size()>256)panel.marks.erase(panel.marks.begin(),panel.marks.end()-256);
    };
    // Under an EPP's burn the smallest mark, one for each burn; under a
    // BBQ-BOMB's flames a missile's scorch (docs/WEAPON-EFFECTS.md#epp).
    if(world_.sky.stars.empty())for(const auto& c:panel.energy_contacts)if(c.serial>energy_first && c.burn) {
        FlightImpact m{};m.position=c.at;m.normal=c.normal;leave_mark(m,marks::BULLET);
    }
    for(const auto& s:scorched) {
        FlightImpact m{};m.position=s.first;m.normal=s.second;
        leave_mark(m,marks::MISSILE,{},explosion_size(4957,256)*cooling::MISSILE_SCORCH);
    }
    // Effects = low and medium: an effect of a world contact drawn on the
    // surface behind `from` (docs/MARKS-DESIGN.md#spike-on-surface).
    auto on_surface=[&](const FlightImpact& impact,MeshEffect& e,const Vec3& from,std::uint32_t key) {
        e.on_surface=true;e.surface_from=from;e.surface_ref=e.origin;e.surface_key=key;
        e.surface_path[0]=float(impact.velocity.x);e.surface_path[1]=float(impact.velocity.y);e.surface_path[2]=float(impact.velocity.z);
    };
    auto cannon=[&](const FlightImpact& impact,bool player_shot) {
        if(impact.weapon!=FlightWeapon::cannon || impact.expired)return;
        unsigned peek=panel.effect_random;
        for(auto sound:contact_weapon_sounds(impact,player_shot,steering::next_random(peek)))play_at(sound,impact.position);
        const auto& n=impact.normal;
        const auto basis=cannon_contact_basis(steering_tables_,{int(std::lround(n.x*16384)),int(std::lround(n.y*16384)),int(std::lround(n.z*16384))});
        Vec3 drift{};
        const bool target_player=impact.actor_id==scenario.player_id;
        if(target_player)drift=flight.velocity;
        else for(const auto& target:collision_.targets)if(target.id==impact.actor_id){drift=target.velocity;break;}
        const std::array<int,3> raw_velocity={int(std::lround(drift.x*256/1040)),int(std::lround(drift.y*256/1040)),int(std::lround(drift.z*256/1040))};
        auto random=[&] {panel.effect_random=panel.effect_random*12345u+1u;return panel.effect_random&32767;};
        const auto first=panel.effects.size();
        cannon_impact_effects(panel.effects,impact,effect_clock,player_shot,basis,raw_velocity,target_player,random,collision_.space);
        // The player's Corsair Plasma draws one shape of its own (the plasma
        // branch of cannon_secondary_effects): it keeps the place it struck.
        const bool plasma=player_shot && impact.type==11;
        weapon_fx(panel.effects,first,plasma?WeaponFx::plasma:WeaponFx::cannon);
        if(plasma)for(auto k=first;k<panel.effects.size();++k) {
            auto& e=panel.effects[k];
            e.contact=impact.position;e.contact_normal=n;
            const auto& v=impact.velocity;
            const double speed=std::sqrt(v.x*v.x+v.y*v.y+v.z*v.z);
            if(speed>0 && (impact.actor_id>=0 || !(n.x || n.y || n.z)))e.contact_normal={-v.x/speed,-v.y/speed,-v.z/speed};
            if(impact.actor_id>=0)e.contact_drift={float(drift.x/1000.),float(drift.y/1000.),float(drift.z/1000.)};
        }
        // The original scatters the spike, whose hot spot is the light the
        // mark cools from, by up to 1,000 units along a surface tangent and
        // along the normal (rows 0 and 2 of the contact basis). At Low and
        // Medium the spike's remastered form keeps the move across the surface
        // and stands on the surface behind it, and the mark lies there too.
        if(panel.effects.size()>first && panel.effects[first].model==5021 && impact.actor_id<0) {
            auto& spike=panel.effects[first];
            const Vec3 d{spike.origin.x-impact.position.x,spike.origin.y-impact.position.y,spike.origin.z-impact.position.z};
            const double off=d.x*n.x+d.y*n.y+d.z*n.z;
            const Vec3 across{d.x-n.x*off,d.y-n.y*off,d.z-n.z*off};
            on_surface(impact,spike,{impact.position.x+across.x,impact.position.y+across.y,impact.position.z+across.z},spike.fx_serial);
            // Its haze dome, at the contact, stands on the surface under it.
            if(panel.effects.size()>first+1 && panel.effects[first+1].model==4972)
                on_surface(impact,panel.effects[first+1],impact.position,panel.effects[first+1].fx_serial);
            leave_mark(impact,marks::BULLET,across);
        } else leave_mark(impact,marks::BULLET);
    };
    for(const auto& impact:flight.impacts)cannon(impact,true);
    for(const auto& impact:scenario.impacts())cannon(impact,false);
    for(const auto& impact:flight.impacts)if(impact.weapon!=FlightWeapon::cannon)
        for(auto sound:contact_weapon_sounds(impact,true,0))play_at(sound,impact.position);
    for(const auto& impact:scenario.impacts())if(impact.weapon!=FlightWeapon::cannon)
        for(auto sound:contact_weapon_sounds(impact,false,0))play_at(sound,impact.position);
    auto laser=[&](const FlightImpact& impact,bool player_shot) {
        if(impact.weapon!=FlightWeapon::laser || impact.expired)return;
        // The lasers whose contact draws a hit (laser_contact_effects).
        if(impact.type==10 || impact.type==12 || impact.type==16 || impact.type==24)leave_mark(impact,marks::LASER);
        const auto& n=impact.normal;
        const auto basis=cannon_contact_basis(steering_tables_,{int(std::lround(n.x*16384)),int(std::lround(n.y*16384)),int(std::lround(n.z*16384))});
        auto random=[&] {panel.effect_random=panel.effect_random*12345u+1u;return panel.effect_random&32767;};
        const auto first=panel.effects.size();
        laser_contact_effects(panel.effects,impact,effect_clock,player_shot,basis,random,&steering_tables_);
        weapon_fx(panel.effects,first,WeaponFx::laser);
        // Its haze dome, its spike (whose scar the burn cools from) and its
        // thrown bits are drawn on the surface where the burn lies.
        if(impact.actor_id<0)
            for(auto k=first;k<panel.effects.size();++k)on_surface(impact,panel.effects[k],impact.position,panel.effects[first].fx_serial);
    };
    for(const auto& impact:flight.impacts)laser(impact,true);
    for(const auto& impact:scenario.impacts())laser(impact,false);
    for(auto* lights:{&panel.lights,&panel.wide_lights})
        lights->erase(std::remove_if(lights->begin(),lights->end(),[&](const TransientLight& light){
            return effect_clock-light.start>=unsigned(light.duration);
        }),lights->end());
    auto explosive=[&](const FlightImpact& impact,bool player) {
        const auto light=missile_contact_light(impact,player,effect_clock);
        if(light.duration)panel.lights.push_back(light);
        const auto& n=impact.normal;
        const auto basis=cannon_contact_basis(steering_tables_,{int(std::lround(n.x*16384)),int(std::lround(n.y*16384)),int(std::lround(n.z*16384))});
        auto random=[&] {panel.effect_random=panel.effect_random*12345u+1u;return panel.effect_random&32767;};
        const auto first=panel.effects.size();
        explosive_contact_effects(panel.effects,impact,effect_clock,basis,random,&steering_tables_,collision_.space);
        weapon_fx(panel.effects,first,WeaponFx::explosive);
        // Presentation only: the pings and the cold dome are the SONIC's. The BBQ-ROCKET fires the same missiles from a
        // Raptor: the ring is both's, and its small hits have a puff of their own (hit_parts.hpp).
        auto missile_hit=[&](std::vector<MeshEffect>& list,std::size_t from) {
            if(impact.weapon==FlightWeapon::missile)for(auto k=from;k<list.size();++k)list[k].missile=std::uint8_t(impact.type);
            // Missile 9's is a Starburst's on a wall or street, whoever fired it.
            if(impact.weapon!=FlightWeapon::missile || !(impact.from_corsair || (impact.type==9 && impact.actor_id<0)))return;
            for(auto k=from;k<list.size();++k) {
                list[k].hit_type=std::uint8_t(impact.type);
                if(impact.from_corsair && impact.actor_id<0)list[k].contact_normal=impact.normal;
            }
        };
        missile_hit(panel.effects,first);
        // Presentation only: which of the first game's bomb blasts it carries at Low.
        const std::uint8_t bomb_blast=impact.weapon!=FlightWeapon::bomb?0:impact.type==11 || impact.type==12?1:impact.type==2?2:0;
        // A scorch only where the first game's blast is drawn: bomb 2's contact
        // draws no shape, so no scorch disc glows for its mark to cool from.
        if(bomb_blast==1)leave_mark(impact,marks::SCORCH);
        for(auto n=first;n<panel.effects.size();++n)panel.effects[n].bomb_blast=bomb_blast;
        // MAING80096bac returns before its blast layers when the contact was
        // off the PAL screen. In a Hor+ side area, create what that gate
        // skipped (not the earlier unarmed type17 smoke, not bombs).
        const bool skipped=impact.weapon!=FlightWeapon::bomb && !(impact.type==17 && impact.age_clock<200);
        auto side_first=panel.wide_effects.size();
        if(skipped && !impact.presentation_visible && impact.wide_visible) {
            auto side=impact;side.presentation_visible=true;
            const auto side_light=missile_contact_light(side,player,effect_clock);
            if(side_light.duration)panel.wide_lights.push_back(side_light);
            auto side_random=[&] {panel.wide_random=panel.wide_random*12345u+1u;return panel.wide_random&32767;};
            side_first=panel.wide_effects.size();
            explosive_contact_effects(panel.wide_effects,side,effect_clock,basis,side_random,&steering_tables_,collision_.space);
            weapon_fx(panel.wide_effects,side_first,WeaponFx::explosive);
            missile_hit(panel.wide_effects,side_first);
        }
        // A missile's or seeker's blast on a wall or street leaves a scorch,
        // whose reach is cooling::MISSILE_SCORCH of the explosion its fire
        // layers start at Low and Medium, and that explosion stands over it
        // (docs/MARKS-DESIGN.md#missile-scorch). Type 7's blast stands up to
        // 7,000 units beyond its contact (type7_contact_effects) and the
        // unarmed type 17 makes no blast: neither leaves one. Presentation only.
        const bool missile=(impact.weapon==FlightWeapon::missile || impact.weapon==FlightWeapon::seeker) && impact.actor_id<0 &&
            !impact.expired && !impact.pulse && !collision_.space && impact.type!=7 && skipped &&
            (impact.normal.x || impact.normal.y || impact.normal.z);
        if(missile) {
            // The first fire layer drawn starts the explosion: the smallest delay, then the first listed.
            auto blast=[](const std::vector<MeshEffect>& list,std::size_t from) {
                const MeshEffect* fire=nullptr;
                for(auto k=from;k<list.size();++k)
                    if(explosion_size(list[k].model,list[k].start_scale)>0 && (!fire || list[k].delay<fire->delay))fire=&list[k];
                return fire?explosion_size(fire->model,fire->start_scale):0.f;
            };
            auto stand=[&](std::vector<MeshEffect>& list,std::size_t from) {
                std::uint32_t key=0;
                for(auto k=from;k<list.size();++k) {
                    auto& e=list[k];
                    // Its fire layers, and a spherical wave that the surface cuts (wave_shells.hpp).
                    if(!(explosion_size(e.model,e.start_scale)>0) && !(e.wave_shell && e.model==3506))continue;
                    if(!key)key=e.fx_serial;
                    e.surface_blast=true;e.surface_from=impact.position;e.surface_normal=impact.normal;e.surface_key=key;
                    e.surface_path[0]=float(impact.velocity.x);e.surface_path[1]=float(impact.velocity.y);e.surface_path[2]=float(impact.velocity.z);
                }
            };
            float size=blast(panel.effects,first);
            if(!(size>0))size=blast(panel.wide_effects,side_first);
            if(!(size>0)) {
                // Off the screen nothing is drawn, but the scorch is left as
                // if it were, from a copy of the effects' random state.
                std::vector<MeshEffect> unseen;auto shown=impact;shown.presentation_visible=true;
                unsigned state=panel.effect_random;
                auto copy=[&] {state=state*12345u+1u;return state&32767;};
                explosive_contact_effects(unseen,shown,effect_clock,basis,copy,&steering_tables_,collision_.space);
                size=blast(unseen,0);
            }
            stand(panel.effects,first);stand(panel.wide_effects,side_first);
            if(size>0)leave_mark(impact,marks::MISSILE,{},size*cooling::MISSILE_SCORCH);
        }
    };
    for(const auto& impact:flight.impacts)explosive(impact,true);
    for(const auto& impact:scenario.impacts())explosive(impact,false);
    for(const auto& death:scenario.takeCivilianDestruction()) {
        // Unlike aircraft, the original car gates sound as well as visuals.
        // Side-area cars retain the established separate presentation RNG.
        if(!death.visible && !death.wide)continue;
        const bool side=!death.visible;
        auto& effects=side?panel.wide_effects:panel.effects;
        auto& fragments=side?panel.wide_fragments:panel.fragments;
        auto& random=side?panel.wide_random:panel.effect_random;
        const auto& car=death.vehicle;const auto at=flight_math::world_vec(car.road.position);
        if(car.flying || (!death.blast_damage && death.weapon==FlightWeapon::cannon)) {
            auto drift=car.road.velocity;for(auto& v:drift)v/=2;
            impact_sparks(effects,at,drift,1,effect_clock,random);
            civilian_burst_layers(effects,at,car.road.velocity,effect_clock,random);
            auto inherited=car.road.velocity;inherited[1]=std::max(100,inherited[1]);
            launch_fragment_model(fragments,world_,steering_tables_,car.model,car.road.position,
                steering::heading_matrix(steering_tables_,car.road.yaw),car.road.position,inherited,
                effect_clock,random,0,0,{2400,2400,81920,false});
            play_at({1224,255,256},at);
            const auto eye=flight_math::fixed(view_at_end.eye);
            auto& shake=side?panel.wide_shake:panel.camera_shake;
            shake.trigger(300,std::abs(car.road.position[0]-eye[0])+std::abs(car.road.position[1]-eye[1])+std::abs(car.road.position[2]-eye[2]));
        } else {
            civilian_ground_layers(effects,at,effect_clock,random);
            fragments.push_back(civilian_wreck(steering_tables_,car.model,car.road.position,
                car.road.velocity,car.road.yaw,effect_clock,random,death.blast_damage,
                flight_math::fixed(death.blast_origin)));
        }
    }
    for(const auto& blast:scenario.placed_blasts_) {
        play_at({1224,255,128},blast.origin);
        if(blast.stage==Scenario::PlacedBlast::removal) {
            if(!collision_.space) {
                const int occupied=std::count_if(panel.effects.begin(),panel.effects.end(),[](const auto& e){return e.budgeted;})
                    +std::count_if(panel.fragments.begin(),panel.fragments.end(),[](const auto& f){return !f.primary;});
                launch_scenery_groups(panel.fragments,world_,steering_tables_,blast.model,
                                      flight_math::fixed(blast.origin),blast.yaw,effect_clock,occupied);
            }
            if(blast.region==panel.world_region &&
                (collision_.effect_visible(blast.origin,blast.model,256) ||
                 (collision_.wide_visible && collision_.wide_visible(blast.origin,blast.model,256))))
                panel.destruction_flash.trigger(effect_clock,blast.flags&16?2500:1100);
        } else {
            const bool scripted=blast.stage==Scenario::PlacedBlast::scripted;
            placed_blast_layers(panel.effects,blast.origin,blast.half,scripted?10:5,
                                effect_clock,steering_tables_,panel.effect_random);
            const auto delta=flight_math::fixed(flight_math::sub(blast.origin,view_at_end.eye));
            panel.camera_shake.trigger(scripted?850:950,std::abs(delta[0])+std::abs(delta[1])+std::abs(delta[2]));
        }
    }
    scenario.placed_blasts_.clear();
    auto& explosions=panel.explosions;
    explosions.erase(std::remove_if(explosions.begin(),explosions.end(),[&](const Explosion& e){
        return pal_clock(panel.elapsed_fields)-pal_clock(e.start)>=e.duration_ms+e.delay_ms;
    }),explosions.end());
    for (const auto& actor:scenario.actors) {
        if (actor.id<0) continue;
        const bool finished=actor.destroyed && (!actor.active || !actor.death_until);
        if (finished && !was_destroyed_[actor.id] && actor.radius>0 && actor.model &&
            !(collision_.space && actor.scripted_asteroid())) {
            const bool orion=actor.steering.type==132 && !collision_.space;
            // MAING765f8 is shared by ordinary aircraft final destruction and
            // Orion's delayed finale. Its urban authored chunks use the same
            // launch/expiry path; its orbital selector has equivalent authored
            // geometry and wraps the same launch core with space-specific physics.
            const bool aircraft_breakup=orion || actor.actor_class==1 || actor.actor_class==3;
            // Presentation only: the destruction's two ray sheets and its first glow, which the remastered
            // effects draw as its crown (docs/WEAPON-EFFECTS.md#crown).
            auto crown=[&](std::vector<MeshEffect>& list,std::size_t from) {
                for(auto k=from;k<list.size();++k) {
                    list[k].crown=list[k].model==5092?1:list[k].model==4978?2:0;
                    list[k].crown_group=effect_clock*64u+std::uint32_t(actor.id)+1u;
                }
            };
            if(aircraft_breakup) {
                const int role=aircraft_role(actor,scenario.player_id);
                play_at({1224,role==15?245:255,role==15?256:216},actor.position);
                if(!parent_visible[actor.id]) {
                    // MAING800765f8 stops after the sound off the PAL screen.
                    // A Hor+ side-area death gets the same visible layers from
                    // presentation-only state; see docs/DISPLAY.md.
                    if(wide_parent[actor.id]) {
                        const auto origin=flight_math::fixed(actor.position),eye=flight_math::fixed(view_at_end.eye);
                        panel.wide_shake.trigger(role==15?350:450,std::abs(origin[0]-eye[0])+std::abs(origin[1]-eye[1])+std::abs(origin[2]-eye[2]));
                        if(role!=15)panel.destruction_flash.trigger(effect_clock);
                        impact_sparks(panel.wide_effects,actor.position,{},1,effect_clock,panel.wide_random,collision_.space);
                        const auto pose=cannon_contact_basis(steering_tables_,{-basis[6],-basis[7],-basis[8]});
                        auto random=[&] {panel.wide_random=panel.wide_random*12345u+1u;return panel.wide_random&32767;};
                        radial_smoke_effects(panel.wide_effects,actor.position,pose,effect_clock,0,steering_tables_,collision_.space,random);
                        const auto sheets=panel.wide_effects.size();
                        destruction_sheets(panel.wide_effects,actor.position,{},effect_clock);
                        orion_secondary_effects(panel.wide_effects,actor.position,pose,actor.steering.motion.velocity,effect_clock,random);
                        crown(panel.wide_effects,sheets);
                        launch_fragment_hierarchy(panel.wide_fragments,world_,steering_tables_,actor.model,actor.shape_tree,
                            actor.hierarchy,origin,actor.steering.orientation,actor.steering.motion.velocity,
                            effect_clock,panel.wide_random,aircraft_fragment_profile(role,collision_.space));
                    }
                    was_destroyed_[actor.id]=finished;continue;
                }
                const auto shake_origin=flight_math::fixed(actor.position),shake_eye=flight_math::fixed(view_at_end.eye);
                const int shake_distance=std::abs(shake_origin[0]-shake_eye[0])+std::abs(shake_origin[1]-shake_eye[1])+std::abs(shake_origin[2]-shake_eye[2]);
                panel.camera_shake.trigger(role==15?350:450,shake_distance);
                if(role!=15)panel.destruction_flash.trigger(effect_clock);
                impact_sparks(panel.effects,actor.position,{},1,effect_clock,panel.effect_random,collision_.space);
                const auto pose=cannon_contact_basis(steering_tables_,{-basis[6],-basis[7],-basis[8]});
                auto random=[&] {panel.effect_random=panel.effect_random*12345u+1u;return panel.effect_random&32767;};
                radial_smoke_effects(panel.effects,actor.position,pose,effect_clock,0,steering_tables_,collision_.space,random);
                const auto sheets=panel.effects.size();
                destruction_sheets(panel.effects,actor.position,{},effect_clock);
                orion_secondary_effects(panel.effects,actor.position,pose,actor.steering.motion.velocity,effect_clock,random);
                crown(panel.effects,sheets);
                const auto origin=flight_math::fixed(actor.position);
                launch_fragment_hierarchy(panel.fragments,world_,steering_tables_,actor.model,actor.shape_tree,
                    actor.hierarchy,origin,actor.steering.orientation,actor.steering.motion.velocity,
                    effect_clock,panel.effect_random,aircraft_fragment_profile(role,collision_.space));
            } else if(actor.actor_class!=6)explosions.push_back({actor.position,actor.radius,panel.elapsed_fields,640u,0u});
        }
        was_destroyed_[actor.id]=finished;
    }
    if(!panel.fragments.empty()) {
        unsigned occupied=std::count_if(panel.fragments.begin(),panel.fragments.end(),[](const auto& f){return !f.primary;});
        panel.effects.erase(std::remove_if(panel.effects.begin(),panel.effects.end(),[&](const auto& e) {
            if(!e.budgeted)return false;
            return occupied++>=35;
        }),panel.effects.end());
    }
    if(panel.wide_effects.size()+panel.wide_fragments.size()>wide_mark)
        panel.wide_spawned+=unsigned(panel.wide_effects.size()+panel.wide_fragments.size()-wide_mark);
    // The side-area list keeps its own 35-entry budget, independent of the original.
    if(!panel.wide_fragments.empty()) {
        unsigned occupied=std::count_if(panel.wide_fragments.begin(),panel.wide_fragments.end(),[](const auto& f){return !f.primary;});
        panel.wide_effects.erase(std::remove_if(panel.wide_effects.begin(),panel.wide_effects.end(),[&](const auto& e) {
            if(!e.budgeted)return false;
            return occupied++>=35;
        }),panel.wide_effects.end());
    }
    const int damage=scenario.takePlayerDamage()+flight.contact_damage;
    if (damage || !flight.civilian_contacts.empty()) audio_.play("collision",.38);
    rearm();
    const auto& current=scenario.actors.at(scenario.player_id); // after a Story 7 handover
    flight.hull=(current.hull*100+current.max_hull-1)/current.max_hull;
    if (!current.hull) scenario.failPlayer();
    messages();
    if (scenario.result!=MissionResult::flying) {panel.screen=Screen::result;audio_.pause(false);}
    const auto primary_sound=primary_weapon_sound(flight.inventory.vehicle,flight.inventory.primary);
    if(!source_.cinematic && input.primary_fire && flight.cannon_charge>0 && primary_sound.resource) {
        const auto level=spatial_level(steering_tables_,primary_sound.volume,flight_math::fixed(flight.position),
                                       listener_position,right);
        audio_.cannon_loop(primary_sound.resource,level.left/16320.,level.right/16320.,primary_sound.pitch/256.);
    }
    audio_.field(source_.cinematic ? source_.cinematic_mood : scenario.mood,
                 source_.cinematic && source_.custom_required<0 && scenario.result==MissionResult::flying);
}
void Session::report(std::ostream& os) const {
    os<<std::setprecision(12)<<"field "<<fields<<" screen "<<int(panel.screen)<<" pos "<<flight.position.x
      <<" "<<flight.position.y<<" "<<flight.position.z<<" yaw "<<flight.yaw<<" bank "<<flight.roll
      <<" hull "<<flight.hull<<" waypoint "<<scenario.waypointActor()<<" aim "<<flight.aimed_actor
      <<" shots "<<flight.primary_shots<<" "<<flight.secondary_shots<<" seekers "<<flight.seekers
      <<" view "<<flight.view_mode<<" shell "<<int(flight.cockpit_visible)<<" scripted "<<int(bool(scenario.scriptedView()));
    if(!scenario.berths.empty())
        os<<" berths "<<std::count_if(scenario.berths.begin(),scenario.berths.end(),[](const auto& b){return b.visited;})
          <<'/'<<scenario.berths.size()<<" dock_start "<<flight.dock_start<<" camera_setup "<<flight.camera_distance<<','<<flight.camera_height
          <<','<<flight.camera_tilt<<" flash_start "<<panel.dock_flash_start;
    if(source_.custom_required>=0)
        os<<" model "<<collision_.player_model<<" hud "<<(panel.first_game_hud(flight.inventory.vehicle)?"GP1":"GP2");
    os<<" audible "<<audio_.audible_frames<<" result "<<int(scenario.result)<<" events";
    for (int i:scenario.fired) os<<" "<<i;
    os<<" messages";
    for (auto& m:scenario.messages) os<<" "<<m.index;
    os<<" objectives";
    for (unsigned i=0;i<scenario.objective.size();++i)
        if (scenario.objective[i]!=ObjectiveState::hidden) os<<" "<<i<<"="<<int(scenario.objective[i]);
    os<<"\n";
}
} // namespace woj::mission
