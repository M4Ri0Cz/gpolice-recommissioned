#include "win32hle.h"
#include "controls_strafe.h"
#include "controls_strafe_math.h"
#include <limits.h>
#include <string.h>

static int enabled,direction,allowed,replay_input;
static unsigned left_scan=255,right_scan=255,last_sim,has_sim,input_at;
static uint32_t owner,transform;
static int command,sliding;
static unsigned tick_remainder;
enum { GP_STRAFE_TICK_MS = GP_STRAFE_TIMER_END };
static struct gp_strafe_binding_gate gate={0,0,1,1};

static void binding_reset(void) {
    gate=(struct gp_strafe_binding_gate){0,0,1,1};
}
static void reset(void) {
    replay_input=0;direction=allowed=0;owner=transform=0;has_sim=0;
    command=sliding=0;tick_remainder=0;
}
static int ordinary(void) {
    uint32_t mode=MEM32(0x5324ac);
    return enabled && (mode&1) && !(mode&0x3fe0) && !MEM32(0x53256c) &&
        (!MEM32(0x509e64)||replay_input) && MEM32(0x5324b8)==0xe0;
}
int gp_controls_strafe_lean(void) {
    return ordinary() && owner && owner==MEM32(0x531180) &&
        transform==MEM32(owner+0x2c)?gp_strafe_bank(command):0;
}
static unsigned valid_scan(unsigned code) {
    return !code || code>=0xe0 || code==1 || code==0x1c || code==0x9c?255:code;
}
void gp_controls_strafe_configure(int on,unsigned left,unsigned right) {
    enabled=!!on;left_scan=valid_scan(left);right_scan=valid_scan(right);
    if(right_scan==left_scan)right_scan=255;
    reset();binding_reset();
}
void gp_controls_strafe_menu(void) {
    binding_reset();replay_input=0;direction=allowed=0;has_sim=0;
    if(!MEM32(0x532494))reset();
}
static unsigned sanitize(uint32_t address) {
    unsigned map[14];memcpy(map,hle_ptr(address),sizeof map);
    unsigned removed=gp_strafe_sanitize_keys(map,left_scan,right_scan);
    if(removed)memcpy(hle_ptr(address),map,sizeof map);
    return removed;
}
void gp_controls_strafe_input(uint32_t *mask,const uint8_t keys[256],
                              unsigned pad_bits,unsigned mouse_bits,int valid,int focused,int active) {
    replay_input=0;
    if(!enabled){binding_reset();return;}
    int keyboard=MEM32(0x5324b8)==0xe0;
    if(keyboard) {
        uint32_t table=MEM32(0x5009b4);
        if(table>=0x4f9000 && table<=0x52c000-14*4)*mask&=~sanitize(table);
        (void)sanitize(0x52cd80);
    }
    unsigned held=(left_scan<224 && (keys[left_scan]&0x80)?1u:0u)|
                  (right_scan<224 && (keys[right_scan]&0x80)?2u:0u);
    allowed=ordinary() && !MEM32(0x532494) && !(*mask&0x800) && focused && active;
    direction=gp_strafe_gate_step(&gate,held | (pad_bits&3),mouse_bits&3,valid,allowed);
    input_at=hle_ticks_ms();
    if(!allowed) {
        has_sim=0;
        if(!MEM32(0x532494) || !ordinary())reset();
    }
}
/* The original PC and PAL transform setters both integrate velocity * elapsed
 * milliseconds / 256. Their angular units are also identical (one turn=65536).
 * Use the actual PC transform and the current contact-modified velocity. */
static int32_t project(const int16_t *basis, const int32_t vector[3]) {
    int64_t total = 0;
    for (unsigned axis = 0; axis < 3; ++axis)
        total += (int64_t)basis[axis] * vector[axis];
    /* OEM 0x4c3398/0x4e64c0 arithmetically shifts the signed dot product. */
    total = total >= 0 ? total / 16384 : -((-total + 16383) / 16384);
    return total < INT32_MIN ? INT32_MIN : total > INT32_MAX ? INT32_MAX : (int32_t)total;
}

void gp_controls_strafe_flight(unsigned branch, int thrust, uint32_t player, uint32_t frame) {
    if (!allowed || !ordinary() || MEM32(0x532494) || hle_ticks_ms() - input_at > 250 ||
        !player || !frame || player != MEM32(0x531180)) return;
    if (branch > 1) { reset(); return; }
    uint32_t tr = MEM32(player + 0x2c);
    if (!tr) return;
    unsigned now = MEM32(frame + (branch ? 0x7e : 0x7a));
    unsigned elapsed = has_sim ? now - last_sim : 0;
    if (owner != player || transform != tr || elapsed > 1000) {
        if (owner || elapsed > 1000) { binding_reset(); direction = 0; }
        command = sliding = 0;
        tick_remainder = 0;
        elapsed = 0;
    }
    owner = player; transform = tr; last_sim = now; has_sim = 1;
    /* The PAL ship advances once per logic update. Carry fractional time so
       display refresh, repeated calls at the same timestamp and pause do not
       make the controls accelerate or decay at different speeds. */
    unsigned total = tick_remainder + elapsed;
    unsigned ticks = total / GP_STRAFE_TICK_MS;
    tick_remainder = total % GP_STRAFE_TICK_MS;
    if (direction) sliding = 1;
    if (!sliding) return;

    int16_t basis[9];
    int32_t world[3], local[3];
    memcpy(basis, hle_ptr(tr + 0x24), sizeof basis);
    uint32_t world_at = frame + (branch ? 0x22 : 0x1a);
    memcpy(world, hle_ptr(tr + 0x80), sizeof world);
    if (thrust && MEM32(0x531230)) world[1] = 0; /* OEM separates hover Y here. */
    if (!thrust && !ticks) {
        memcpy(hle_ptr(world_at), world, sizeof world);
        return;
    }
    int32_t before[3];
    for (unsigned i = 0; i < 3; ++i) before[i] = project(basis + 3*i, world);
    memcpy(local, before, sizeof local);
    /* Recommissioned's separate airbrake remains available. The PC brake
       zeroes the ordinary thrust demand; it also releases the slide command. */
    int brake = !!(MEM32(frame + (branch ? 0x62 : 0x76)) & 4);
    for (unsigned i = 0; i < ticks; ++i)
        gp_strafe_tick(&command, brake ? 0 : direction, thrust,
                       (int16_t)MEM16(0x5095b8), local);

    if (thrust) {
        /* PC thrust has already computed its surge in craft-local space.
         * Subsequent native hover/altitude and collision handling run normally. */
        local[2] = (int32_t)MEM32(frame + (branch ? 0x52 : 0x32) + 8);
    }
    /* Apply only changes to the live velocity. Sending the whole vector on a
       Q14 round trip every PC update slowly erodes it even at zero elapsed time.
       The same delta method handles non-cardinal turns and contact impulses. */
    for (unsigned axis = 0; axis < 3; ++axis) {
        int64_t total = 0;
        for (unsigned k = 0; k < 3; ++k)
            total += (int64_t)basis[k*3 + axis] * ((int64_t)local[k] - before[k]);
        int64_t value = (int64_t)world[axis] + total / 16384;
        world[axis] = value < INT32_MIN ? INT32_MIN : value > INT32_MAX ? INT32_MAX : (int32_t)value;
    }
    memcpy(hle_ptr(world_at), world, sizeof world);
    if (!direction && !command && local[0] == 0) sliding = 0;
}

uint32_t gp_controls_strafe_roll(uint32_t player, uint32_t base_roll) {
    if (!player || player != owner) return base_roll;
    return (uint32_t)(int32_t)(int16_t)((int16_t)base_roll + gp_controls_strafe_lean());
}

int gp_controls_strafe_record_direction(void){return allowed?direction:0;}
void gp_controls_strafe_replay_direction(int value){
    replay_input=1;allowed=ordinary()&&!MEM32(0x532494);
    direction=allowed?(value<0?-1:value>0?1:0):0;input_at=hle_ticks_ms();
}
unsigned gp_controls_strafe_record_timer(void){return owner?tick_remainder:GP_STRAFE_TIMER_NONE;}
void gp_controls_strafe_replay_timer(unsigned timer){
    if(timer<GP_STRAFE_TIMER_END)tick_remainder=timer;else reset();
}
