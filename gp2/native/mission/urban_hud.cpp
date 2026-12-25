#include "render.hpp"
#include "hud_instruments.hpp"

#include <algorithm>
#include <string>

namespace woj::mission {
void Renderer::urban_instruments(const Scenario& scenario,const Flight& f,const Panel& panel) const {
    const bool raptor=f.inventory.vehicle==PlayerVehicle::raptor;
    const bool rhino=f.inventory.vehicle==PlayerVehicle::rhino;
    const bool gyro=!raptor && !rhino;
    const auto& player=scenario.actors.at(scenario.player_id);
    const int hull=std::clamp(100*player.hull/std::max(1,player.max_hull),0,100);
    auto patch=[&](int id,int x,int y,int u,int v,int w,int h,bool flip_u=false,bool flip_v=false) {
        if(w<=0 || h<=0)return;
        glColor4f(1,1,1,.5f);
        region(id,x,y,w,h,u+.5f+(flip_u?w:0),v+.5f+(flip_v?h:0),flip_u?-w:w,flip_v?-h:h);
    };
    auto number=[&](int value,int x,int y,bool right,int red,int green,int blue) {
        glColor3ub(red,green,blue);
        instrument_text(std::to_string(value),x,y,right);
    };

    auto gauge=[&](int value,int x,int y,bool right,int red,int green,int blue) {
        if(!remastered_fonts_) {number(value,x,y,right,red,green,blue);return;}
        glColor3ub(red,green,blue);
        auxiliary_text(fonts::Auxiliary::segments,std::to_string(value),x,y,6,8,right,true);
    };

    const auto name=[&](int slot)->std::string_view {
        return slot>=0 && std::size_t(slot)<panel.weapon_names.size()?std::string_view(panel.weapon_names[slot]):"EMPTY";
    };
    const int selected=f.inventory.secondary;
    if(panel.first_game_hud(f.inventory.vehicle)) {
        // PC shield atlas runs from full to depleted. The PAL simulation
        // still supplies the readings, including each selected slot.
        glColor3ub(255,255,255);
        sprite(107122-(hull+5)/10,276,8,36,36);
        gauge(hull,300,22,true,80,255,108);
        glColor3ub(80,255,108);
        instrument_text("ALT",10,205);
        instrument_text("THR",10,218);
        gauge(int(f.position.y)/256,72,205,true,80,255,108);
        const int throttle=std::clamp((std::abs(f.gyro_throttle())-100)*100/130,0,100);
        gauge(throttle,72,218,true,80,255,108);
        auto reading=[&](int slot,int amount,int y) {
            glColor3ub(80,255,108);
            instrument_text(name(slot),226,y);
            gauge(amount,307,y,true,80,255,108);
            scene_gl::disable(GL_TEXTURE_2D);
            hud_instruments::bar(226,y+7,81,2,std::clamp(amount,0,99)/99.f);
        };
        reading(f.inventory.primary,f.inventory.slots[f.inventory.primary],205);
        reading(selected,f.inventory.secondary_amount(),218);
    } else {
        if(rhino) {
            // GP3DGR 800c94f8. The left horizontal scale is the hull. The dial is road speed.
            if(presentation_.hd_instruments) {
                scene_gl::disable(GL_TEXTURE_2D);
                hud_instruments::rhino_status(hull);
            } else {
                patch(3698,8,124,0,12,63,51,false,true);
                glPushMatrix();glTranslatef(71,187,0);glRotatef(-90,0,0,1);
                patch(3699,0,0,0,0,63,31);glPopMatrix();
                const int fill=hull*40/100;
                patch(3698,69-fill,162,61-fill,0,fill+2,12,false,true);
            }
            const int speed=f.rhino.forward;
            gauge(speed/150,288,185,true,255,0,0);
            if(speed!=0) {
                int x0=228,y0=186,x1=247,y1=186;
                if(speed>0) {
                    const int angle=speed*28470/12000-32768;
                    const int cs=space_math_.cosine(angle),sn=space_math_.sine(angle);
                    x0=260+(32*cs>>14);y0=186+(32*sn>>14);
                    x1=260+(13*cs>>14);y1=186+(13*sn>>14);
                }
                scene_gl::disable(GL_TEXTURE_2D);glColor3ub(0,0,200);glBegin(GL_LINES);
                glVertex2i(x0,y0);glVertex2i(x1,y1);glEnd();
            }
        } else {
            const int drive=raptor?f.raptor.forward_command:f.gyro_throttle();
            int percent=0,extent=0;
            if(raptor) {
                const int limit=drive<0?3994:6346;
                percent=std::abs(drive)*100/limit;
                extent=std::abs(drive)*30/limit;
                if(!presentation_.hd_instruments)patch(drive<0?3505:3504,19,drive<0?150:128-extent,0,drive<0?0:30-extent,63,extent);
            } else {
                const int amount=f.gyro_gear()==1?std::max(0,drive-100):f.gyro_gear()==2?std::max(0,-drive-100):0;
                percent=amount*100/130;extent=amount*31/130;
                if(!presentation_.hd_instruments)patch(f.gyro_gear()==1?3050:3051,14,f.gyro_gear()==1?121-extent:137,0,
                      f.gyro_gear()==1?31-extent:0,31,extent);
            }
            gauge(percent,raptor?16:9,raptor?136:126,false,0,250,0);
            gauge(hull,raptor?300:307,raptor?136:126,true,hull<51?250:0,hull<11?0:250,0);
            if(presentation_.hd_instruments) {
                scene_gl::disable(GL_TEXTURE_2D);
                hud_instruments::drive(hud_instruments::urban_scale(raptor,false),percent,raptor?drive<0:f.gyro_gear()==2);
                hud_instruments::hull(hud_instruments::urban_scale(raptor,true),hull);
            } else {
                const int top=std::max(0,hull-50)*31/50,bottom=std::min(hull,50)*31/50;
                patch(raptor?3502:3047,raptor?266:290,(raptor?129:120)-top,0,31-top,raptor?63:31,top);
                patch(raptor?3503:3049,raptor?266:291,(raptor?181:168)-bottom,0,31-bottom,raptor?63:31,bottom);
            }
        }

        // GAMEGYRO 800ca4c0/800cae70 and GAMERAPT 8010db04.
        const int y=gyro?220:raptor?202:201,primary_x=gyro?54:raptor?79:67,secondary_x=gyro?235:213;
        const int primary_y=gyro?215:raptor?197:195,secondary_y=gyro?215:raptor?197:196;
        auto charge=[&](int x,int y,int amount) {
            if(presentation_.hd_instruments)hud_instruments::bar(x,y,16,6,amount/99.f);
            else patch(3057,x,y,5,23,16*std::clamp(amount,0,99)/99,8);
        };
        auto well=[&](int x,int y) {
            if(presentation_.hd_instruments) {
                scene_gl::disable(GL_TEXTURE_2D);hud_instruments::well(x+2,y+1,24,10);
            } else patch(3057,x,y,0,10,31,13);
        };
        well(primary_x,primary_y);
        charge(primary_x+5,primary_y+3,f.inventory.slots[f.inventory.primary]);
        glColor3ub(255,0,0);
        instrument_text(name(f.inventory.primary),gyro?(f.inventory.primary?12:18):raptor?43:31,rhino?200:y);
        well(secondary_x,secondary_y);
        const int ammo=f.inventory.secondary_amount();
        auto preview=f.inventory;
        const int x=gyro?264:242;
        const int elapsed=f.armament.clock-f.armament.cycle_last;
        const bool sliding=f.armament.previous_secondary>=0 && elapsed>=0 && elapsed<=200;
        const int shift=sliding?elapsed*8/200:0;
        if(sliding)preview.secondary=f.armament.previous_secondary;
        for(int row=0;row<(sliding?4:3);++row) {
            const int red=row==0?255:row==1?90:45;
            const int green=row==0?255-shift*255/8:row==1?90+shift*165/8:row==2?45+shift*45/8:shift*45/8;
            glColor3ub(sliding?0:red,sliding?green:0,0);
            instrument_text(name(preview.secondary),x,y+8*row-shift);
            preview.select_secondary(true);
        }
        if(ammo<0) {
            glColor3ub(200,200,200);
            instrument_text("**",gyro || rhino?243:221,rhino?220:y);
        } else if(ammo>0) {
            const bool energy=(gyro && selected==4) || (raptor && (selected==5 || selected==6));
            const bool command=(gyro && (selected==5 || selected==6)) || (rhino && selected==3);
            if(energy)charge(secondary_x+5,secondary_y+3,ammo);
            else if(!command)number(ammo,gyro?244:222,y,false,255,0,0);
        }
    }
    const int clock=pal_clock(panel.elapsed_fields),phase=clock%1024;
    auto readout=[&](int id,bool waypoint) {
        if(id<0 || std::size_t(id)>=scenario.actors.size())return;
        const auto& a=scenario.actors[id];
        const int x=waypoint?268:49;
        glColor3ub(200,0,0);instrument_text(waypoint?"WAYPOINT":"TARGET",x,9,waypoint);
        if(waypoint && scenario.waypointMarker(id)) {instrument_text("MARKER",x,16,true);return;}
        constexpr const char* names[]={"G-POLICE","GANG","MARINE","CIVILIAN","KINCAID","MARINE","STREET GANG"};
        constexpr std::array<std::array<int,3>,7> colours{{{0,0,128},{0,128,0},{128,0,0},{64,128,128},
                                                           {240,240,16},{255,0,0},{255,128,0}}};
        const bool classified=a.target_known() && a.side>=0 && a.side<7;
        const auto colour=classified?colours[a.side]:std::array<int,3>{128,128,128};
        glColor3ub(colour[0],colour[1],colour[2]);instrument_text(classified?names[a.side]:"UNKNOWN",x,16,waypoint);
        if(classified) {
            glColor3ub(0,200,0);instrument_text(a.name,x,23,waypoint);
            const int emblem=a.side==0?3065:a.side==2 || a.side==4 || a.side==5?3066:a.side==1 || a.side==6?3064:3063;
            const int ex=waypoint?(a.side==0?275:a.side==2?280:281):(a.side==0?8:a.side==2?12:13);
            const int width=a.side==0?63:31,height=a.side==0?15:31;
            scene_gl::interface_emission(0,presentation_.hd_instruments);
            if(presentation_.hd_instruments) {
                hud_emblems_.draw(emblem,layout_.frame.w,layout_.frame.h,ex,32,width,height);
            } else {
                glColor3ub(0,255,0);sprite(emblem,ex,32,width,height);
            }
            scene_gl::interface_emission(SceneShader::hud_gain);
        }
        const bool epp=f.inventory.secondary==(raptor?6:4) && !rhino &&
                       (a.actor_class==1 || a.actor_class==3 || a.actor_class==15);
        const int pool=epp?a.epp_resistance:a.hull;
        if(pool<=0)return;
        const int percent=100*pool/std::max(1,a.max_hull);
        if(rhino) {
            const int amount=std::clamp(percent/5,0,20);
            const int material=waypoint?3700:3701;
            if(presentation_.hd_instruments) {
                const float x=waypoint?270:45;
                scene_gl::disable(GL_TEXTURE_2D);glColor4ub(238,100,24,177);
                for(int i=0;i<amount;i+=2)hud_instruments::rect(x+i*.65f,51-i,4,.9f);
            } else if(textures_.count(material))patch(material,waypoint?231:28,53-amount,0,20-amount,63,amount);
        } else {
            const int pulse=(phase<=512?256-phase/2:(phase-512)/2)&255;
            number(percent,waypoint?299:19,16,waypoint,pulse,0,0);
            if(presentation_.hd_instruments && percent<=100) {
                scene_gl::disable(GL_TEXTURE_2D);
                hud_instruments::target_meter(waypoint?295:27,18,percent,epp);
            } else if(percent<=100) {
                const int height=percent<26?12:percent<51?24:31;
                patch(epp?3054:3053,waypoint?278:10,7,0,0,31,height);
                if(percent>50) {
                    const bool half=percent<=75;
                    patch(epp?3055:3052,waypoint?296:28,half?19:7,0,half?12:0,31,half?12:24);
                }
            }
        }
    };
    readout(panel.tracked,false);readout(scenario.waypointActor(),true);
    if(panel.target_scan.actor>=0 && panel.target_scan.remaining>0) {
        const int done=(5000-panel.target_scan.remaining)*136/5000,width=135-done;
        glColor3ub(phase<151?25:255,0,0);instrument_text("SCANNING",136,202);
        if(width>0) {
            scene_gl::disable(GL_TEXTURE_2D);glBegin(GL_QUADS);
            for(int i=0;i<2;++i) {
                const int x=i?184:done;
                glColor4ub(0,i?255:0,0,128);glVertex2i(x,201);glVertex2i(x,208);
                glColor4ub(0,i?0:255,0,128);glVertex2i(x+width,208);glVertex2i(x+width,201);
            }
            glEnd();
        }
    }
    // The sight is projected with the PAL distance; a wider FOV moves it toward the centre.
    const auto [cx,cy]=fov_point(f.reticle_x,f.reticle_y,false);
    if(panel.radar.waypoint_local) {
        const auto [dx,dy,dz]=*panel.radar.waypoint_local;
        const int yaw=std::int16_t(16384-space_math_.polar(dx,dz).angle);
        const int pitch=space_math_.polar(dz,-dy).angle;
        const bool ahead=std::abs(yaw)<3641 && std::abs(pitch)<3641;
        const int angle=space_math_.polar(dx,-dy).angle;
        auto triangle=[&](int x,int y,int direction,bool small) {
            const int c=space_math_.cosine(direction),s=space_math_.sine(direction);
            glBegin(GL_LINE_LOOP);
            for(const auto pt:small?std::array<RadarPoint,3>{{{5,0},{0,2},{0,-2}}}:
                                    std::array<RadarPoint,3>{{{30,0},{20,-4},{20,4}}}) {
                glVertex2i(x+((c*pt.x-s*pt.y)>>14),y+((s*pt.x+c*pt.y)>>14));
            }
            glEnd();
        };
        scene_gl::disable(GL_TEXTURE_2D);glColor3ub(200,0,0);
        if(ahead) {
            triangle(cx-18,cy-18,8192,true);triangle(cx+18,cy-18,24576,true);
            triangle(cx+18,cy+18,-24576,true);triangle(cx-18,cy+18,-8192,true);
        } else triangle(cx,cy,angle,false);
    }
    if(presentation_.hd_instruments) {
        scene_gl::disable(GL_TEXTURE_2D);hud_instruments::sight(cx,cy,16.5f,16.5f,false);
    } else for(int i=0;i<4;++i)patch(3056,cx+(i&1?-18:3),cy+(i&2?-18:3),0,0,15,15,i&1,i&2);
    const bool tracking=raptor?(selected>=0 && selected<=6):
                        rhino?(selected==0 || selected==1 || selected==3):
                        (selected==0 || selected==1 || selected==4 || selected==5 || selected==6 ||
                         selected==9 || selected==10);
    scene_gl::disable(GL_TEXTURE_2D);glBegin(GL_LINES);
    for(auto axis: {std::pair{-1,0},std::pair{1,0},std::pair{0,-1},std::pair{0,1}}) {
        glColor4ub(tracking?50:255,tracking?255:50,tracking?50:0,128);
        glVertex2i(cx+4*axis.first,cy+4*axis.second);
        glColor4ub(0,0,0,128);glVertex2i(cx+8*axis.first,cy+8*axis.second);
    }
    glEnd();glColor3ub(255,255,255);
}
}
