/* SPDX-License-Identifier: MIT
 * GravityAPI 1.0 - C interface. Copyright (c) 2026 TheRealBatu.
 *
 * One table of functions, got from the GravityAPI mod at run time. Nothing has to be linked.
 * C++ mods use gravityapi.hpp, which finds the table and cleans up by itself.
 *
 * Units: blocks, ticks (20 a second), blocks per tick, degrees. Strength 1 is Minecraft's gravity.
 * Threads: every function may be called from every thread, unless its comment says otherwise.
 */
#ifndef GRAVITYAPI_H
#define GRAVITYAPI_H
#include <stddef.h>
#include <stdint.h>

#define GRAVITYAPI_VERSION "1.0.0"
#define GRAVITYAPI_ABI 1u                       /* rises when an old mod could no longer work */
#define GRAVITYAPI_LIBRARY "libGravityAPI.so"
#define GRAVITYAPI_EXPORT "GravityAPI_Get"

#ifdef __cplusplus
extern "C" {
#endif

typedef int64_t GravityEntity;   /* the game's unique id of an entity; 0 = nobody */
typedef uint64_t GravityHandle;  /* a zone, plate, generator, override, modifier or listener; 0 = none */
typedef struct GravityClient GravityClient; /* your mod's connection */

/* Same numbers as the game's block faces. A direction says where things fall to. */
typedef enum GravityDirection {
    GRAVITY_DOWN = 0, GRAVITY_UP = 1, GRAVITY_NORTH = 2 /* -z */, GRAVITY_SOUTH = 3 /* +z */, GRAVITY_WEST = 4 /* -x */, GRAVITY_EAST = 5 /* +x */,
    GRAVITY_CENTER = 6 /* generators only: towards the generator from every side */
} GravityDirection;

typedef enum GravityResult {
    GRAVITY_OK = 0,
    GRAVITY_BAD_ARGUMENT = 1,   /* null, not finite, out of range, struct_size missing */
    GRAVITY_NOT_READY = 2,      /* no world of this phone is open right now: see state() */
    GRAVITY_NOT_FOUND = 3,      /* no such entity, handle or connection */
    GRAVITY_NOT_POSSIBLE = 4,   /* guests, and mobs that fly, swim or hang, cannot be turned */
    GRAVITY_TOO_MANY = 5
} GravityResult;

typedef enum GravityState {
    GRAVITY_STATE_WAITING = 0,      /* the game is still loading */
    GRAVITY_STATE_UNSUPPORTED = 1,  /* another build of Minecraft: nothing was hooked */
    GRAVITY_STATE_CONFLICT = 2,     /* another gravity mod (GravityClimb) moves the player: nothing was hooked */
    GRAVITY_STATE_DISABLED = 3,     /* switched off by the user */
    GRAVITY_STATE_NO_WORLD = 4,     /* no world, or somebody else's world */
    GRAVITY_STATE_READY = 5         /* a world that runs on this phone is open */
} GravityState;

typedef struct GravityVec3 { double x, y, z; } GravityVec3;
typedef struct GravityQuat { double x, y, z, w; } GravityQuat;
typedef struct GravityBlockPos { int32_t x, y, z; } GravityBlockPos;

/* Every struct starts with its size. Set it before a call (the C++ types do): that keeps old and new versions apart. */

typedef struct GravityInfo {
    uint32_t struct_size;
    int32_t direction;       /* acting now */
    double strength;         /* acting now, never negative */
    int32_t own_direction;   /* set by set_gravity or /gravity */
    double own_strength;
    char source[64];         /* what decides now: "own", "zone \"name\"", "gravity plating", "override \"your.mod\"" ... */
} GravityInfo;

/* The player of this phone in his turned world. */
typedef struct GravityPose {
    uint32_t struct_size;
    uint32_t turned;         /* 1 = GravityAPI walks him; 0 = the game does and frame is identity */
    GravityQuat frame;       /* turns his own directions (y = his up) into the world's */
    GravityVec3 up;          /* his up in the world; turns smoothly */
    GravityVec3 feet, eye;   /* world */
    GravityVec3 look;        /* unit vector, world */
    GravityVec3 velocity;    /* blocks per tick, world */
    int32_t direction;       /* where his feet point */
    int32_t dimension;       /* 0 Overworld, 1 Nether, 2 End */
    uint32_t grounded;
    double width, height;    /* hitbox */
    double fall_distance;
} GravityPose;

typedef struct GravityEntityInfo {
    uint32_t struct_size;
    uint32_t is_player;
    GravityEntity id;
    char type[64];           /* "minecraft:cow" */
    GravityVec3 center;
    int32_t dimension;
    uint32_t movable;        /* 1 = gravity can be changed */
} GravityEntityInfo;

typedef struct GravityZoneDesc {
    uint32_t struct_size;
    int32_t dimension;
    GravityVec3 min, max;    /* world, not only whole blocks */
    int32_t direction;
    double strength;         /* 0 to 20 */
    int32_t priority;        /* the higher one wins, then the smaller zone */
    const char *name;        /* yours, up to 32 characters; shown to the user as "your.mod:name". Null = a number */
} GravityZoneDesc;

typedef struct GravityPlateDesc {
    uint32_t struct_size;
    int32_t dimension;
    GravityBlockPos cell;    /* the free block in front of the wall */
    int32_t side;            /* from the cell to the wall: the direction it pulls */
    int32_t range;           /* 1 to 64 blocks */
    uint32_t repulse;        /* 1 = pushes away */
    uint32_t visible;        /* 1 = drawn as a thin square */
} GravityPlateDesc;

typedef struct GravityGeneratorDesc {
    uint32_t struct_size;
    int32_t dimension;
    GravityBlockPos block;
    double radius;           /* 1 to 128 */
    int32_t direction;       /* or GRAVITY_CENTER */
} GravityGeneratorDesc;

typedef enum GravityEffect {
    GRAVITY_EFFECT_DOWN = 0, GRAVITY_EFFECT_UP, GRAVITY_EFFECT_NORTH, GRAVITY_EFFECT_SOUTH, GRAVITY_EFFECT_WEST, GRAVITY_EFFECT_EAST,
    GRAVITY_EFFECT_DECREASE, GRAVITY_EFFECT_INCREASE, GRAVITY_EFFECT_REVERSE /* strength */, GRAVITY_EFFECT_INVERT /* direction */
} GravityEffect;

/* ---- modifiers: the last word on every gravity, every tick */
typedef struct GravityModifierContext {
    uint32_t struct_size;
    uint32_t is_local_player;
    GravityEntity entity;
    int32_t dimension;
    GravityVec3 feet, center;
    const char *type;        /* "minecraft:player", "minecraft:cow" ... only during the call */
    const char *source;      /* what decided so far; only during the call */
    int32_t direction;       /* in and out */
    double strength;         /* in and out; negative = turned round; clamped to 20 */
} GravityModifierContext;
/* Runs on a game thread while GravityAPI is locked: be quick, do not wait for other threads, call only get_* here. */
typedef void (*GravityModifierFn)(void *user, GravityModifierContext *context);
#define GRAVITY_MODIFY_LOCAL_PLAYER 1u
#define GRAVITY_MODIFY_ENTITIES 2u              /* everything movable within 64 blocks of a player: costs time */

/* ---- events */
typedef enum GravityEventType {
    GRAVITY_EVENT_STATE = 0,        /* value = the new GravityState */
    GRAVITY_EVENT_WORLD_OPENED = 1, /* add zones, plates and generators now: they end with the world */
    GRAVITY_EVENT_WORLD_CLOSED = 2,
    GRAVITY_EVENT_TICK = 3,         /* the player of this phone was moved; 20 a second; dt in value (seconds) */
    GRAVITY_EVENT_CHANGED = 4,      /* direction, strength or source of the player, or direction of an entity */
    GRAVITY_EVENT_LANDED = 5,       /* the player, while turned; value = blocks fallen */
    GRAVITY_EVENT_LEFT_GROUND = 6   /* the player, while turned */
} GravityEventType;
#define GRAVITY_MASK(event) (1u << (event))
#define GRAVITY_ALL_EVENTS 0xffffffffu
typedef struct GravityEvent {
    uint32_t struct_size;
    int32_t type;
    GravityEntity entity;
    int32_t old_direction, direction;
    double old_strength, strength;
    double value;
    GravityVec3 position;
    const char *source;      /* only during the call */
} GravityEvent;
/* Runs on a game thread or on GravityAPI's own, never while it is locked: every function may be called here. */
typedef void (*GravityEventFn)(void *user, const GravityEvent *event);

typedef struct GravityApi {
    uint32_t struct_size;
    uint32_t abi;
    const char *(*version)(void);
    int32_t (*state)(void);                                      /* GravityState */
    size_t (*state_text)(char *out, size_t capacity);            /* for people; returns the length it needs */

    /* ---- your connection. id: like "yourname.yourmod", letters digits . _ -, up to 48 */
    int32_t (*connect)(const char *id, const char *version, GravityClient **out);
    /* Takes away everything you made. When it returns, none of your callbacks runs any more.
       From inside one of your own callbacks it returns at once, and that callback is the last one. */
    int32_t (*disconnect)(GravityClient *client);

    /* ---- reading */
    GravityEntity (*local_player)(void);
    int32_t (*get_gravity)(GravityEntity entity, GravityInfo *out);
    int32_t (*get_pose)(GravityPose *out);
    /* Entities near the player, nearest first, at most a quarter of a second old. type may be null. The first call of a
       world may find nothing yet. Returns how many there are; writes at most capacity. */
    size_t (*get_entities)(GravityVec3 center, double radius, const char *type, GravityEntityInfo *out, size_t capacity);

    /* ---- gravity of one entity */
    int32_t (*set_gravity)(GravityClient *client, GravityEntity entity, int32_t direction, double strength); /* his own; saved with the world */
    int32_t (*reset_gravity)(GravityClient *client, GravityEntity entity);
    int32_t (*add_override)(GravityClient *client, GravityEntity entity, int32_t direction, double strength, int32_t ticks, GravityHandle *out); /* beats every field; ticks < 0 = until removed; the newest wins */
    int32_t (*give_effect)(GravityClient *client, GravityEntity entity, int32_t effect, int32_t ticks, int32_t level); /* level 1 to 10 */
    int32_t (*clear_effect)(GravityClient *client, GravityEntity entity, int32_t effect); /* -1 = all */
    int32_t (*add_velocity)(GravityClient *client, GravityEntity entity, GravityVec3 blocks_per_tick); /* world directions; next tick */

    /* ---- gravity of places. They end with the world, with remove and with your connection */
    int32_t (*add_zone)(GravityClient *client, const GravityZoneDesc *zone, GravityHandle *out);
    int32_t (*update_zone)(GravityClient *client, GravityHandle zone, const GravityZoneDesc *to);
    int32_t (*add_plate)(GravityClient *client, const GravityPlateDesc *plate, GravityHandle *out);
    int32_t (*add_generator)(GravityClient *client, const GravityGeneratorDesc *generator, GravityHandle *out);
    int32_t (*enable_generator)(GravityClient *client, GravityHandle generator, uint32_t on);
    int32_t (*remove)(GravityClient *client, GravityHandle handle); /* any handle of yours */

    /* ---- rules of the world, saved with it */
    int32_t (*get_dimension_strength)(int32_t dimension, double *out);
    int32_t (*set_dimension_strength)(GravityClient *client, int32_t dimension, double strength); /* -20 to 20 */

    /* ---- callbacks */
    int32_t (*add_modifier)(GravityClient *client, uint32_t targets, int32_t priority, GravityModifierFn fn, void *user, GravityHandle *out); /* low priority first */
    int32_t (*add_listener)(GravityClient *client, uint32_t mask, GravityEventFn fn, void *user, GravityHandle *out);

    /* ---- a /gravity command as the owner of the world; runs in the next tick, without a line in the chat */
    int32_t (*command)(GravityClient *client, const char *line);
} GravityApi;

/* The only thing the GravityAPI library exports for mods. Null when it does not know this ABI. */
typedef const GravityApi *(*GravityApiGetFn)(uint32_t abi);

#ifdef __cplusplus
}
#endif
#endif
