// SPDX-License-Identifier: MIT
// GravityAPI inside the game: what the hooks do. The client thread moves the player of this phone, the server
// thread owns commands, fields and the pull on entities, the drawing code only reads. One lock guards everything.
#pragma once
#include "gravityapi/core/Commands.h"
#include "gravityapi/core/Gait.h"
#include "gravityapi/core/Motion.h"
#include "gravityapi/engine/Engine.h"
#include "gravityapi/gravityapi.h"
#include <array>
#include <atomic>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <thread>

/// A connected mod. Shared: a callback that is running keeps it alive.
struct GravityClient {
    int number{};
    std::string id, version;
    std::atomic<bool> gone{};
    std::atomic<int> busy{};   // callbacks running now
};

namespace gravityapi::runtime {
using namespace gravityapi::engine;
double now(); // seconds

/// Something in the world that has a gravity of its own. By unique id.
struct Being {
    bool player{}, dead{};
    std::optional<std::pair<Dir, double>> own; // entities; the player's own is in Mover
    Effects effects;
    [[nodiscard]] bool plain() const { return !own && effects.all.empty(); }
};
struct Line { float x1, y1, x2, y2; std::uint32_t color; float x3{}, y3{}; bool filled{}; }; // filled: a triangle

struct Override { std::uint64_t id; int owner; long long entity; Dir direction; double strength; int ticks; };
struct Modifier { std::uint64_t id; int owner; std::uint32_t targets; int priority; GravityModifierFn fn; void *user; };
struct Listener { std::uint64_t id; std::shared_ptr<GravityClient> owner; std::uint32_t mask; GravityEventFn fn; void *user; };
struct Event { GravityEvent e; std::string source; };
struct Seen { GravityEntity id; std::string type; Vec3 center; int dimension; bool player, movable; };

class Runtime {
public:
    std::recursive_mutex lock;
    Settings settings;

    void open(const std::filesystem::path &dataDir);
    void close();

    // ---- from hooks: client thread
    void inputRead();                      // the game worked out this tick's walking input
    void moved();                          // the game's own movement ran
    void clientTick(Actor *p);
    // ---- from hooks: server thread
    void serverTick(Actor *p);
    bool trusts(const void *state);        // the player's new place comes from this mod
    bool hurts(Actor *victim, void *source);  // false = no damage
    std::optional<std::uint32_t> command(void *context);
    struct Use { Actor *player{}; std::optional<GravityItem> item; std::string kind, before; bool onBlock{}; BlockPos at, cell; Dir face{}; };
    Use useBefore(void *mode, void *stack, const BlockPos *at, int face); // somebody taps with a thing, on a block or in the air
    void useAfter(const Use &u);
    // ---- from hooks: drawing
    void frame(void *screen);
    std::optional<Vec3> viewOf(Actor *a, double alpha);
    std::optional<Vec3> eyeOf(Actor *a, double alpha);
    struct CameraEdit { char *camera{}, *renderer{}; float quat[4]{}, place[3]{}, shake[3]{}; Vec3 eye; };
    CameraEdit cameraBefore(char *renderer);
    void cameraAfter(const CameraEdit &e);
    bool inView(Actor *a);                 // drawn elsewhere than the game thinks: its bones have to move
    bool drawnTurned(Actor *a);
    std::optional<std::array<float, 16>> drawMatrix(Actor *a, const Vec3f &camera, const Vec3f &place);
    Vec3 nameShift(Actor *a, double alpha);

    // ---- the API (Api.cpp)
    int state();
    void setState(int s, const std::string &text); // found out while starting; READY and NO_WORLD follow by themselves
    std::string stateText();
    void watch();                          // state changes that no tick can report; for the worker
    void deliver();                        // calls the listeners; never while the lock is held
    int connect(const char *id, const char *version, GravityClient **out);
    int disconnect(GravityClient *c);
    long long localPlayer();
    int gravityOf(long long id, GravityInfo *out);
    int pose(GravityPose *out);
    size_t entitiesNear(GravityVec3 at, double radius, const char *type, GravityEntityInfo *out, size_t capacity);
    int setGravity(GravityClient *c, long long id, int direction, double strength);
    int addOverride(GravityClient *c, long long id, int direction, double strength, int ticks, GravityHandle *out);
    int giveEffect(GravityClient *c, long long id, int effect, int ticks, int level);
    int clearEffect(GravityClient *c, long long id, int effect);
    int addVelocity(GravityClient *c, long long id, GravityVec3 v);
    int addZone(GravityClient *c, const GravityZoneDesc *z, GravityHandle *out);
    int updateZone(GravityClient *c, GravityHandle h, const GravityZoneDesc *z);
    int addPlate(GravityClient *c, const GravityPlateDesc *p, GravityHandle *out);
    int addGenerator(GravityClient *c, const GravityGeneratorDesc *g, GravityHandle *out);
    int enableGenerator(GravityClient *c, GravityHandle h, bool on);
    int remove(GravityClient *c, GravityHandle h);
    int dimensionStrength(int d, double *out);
    int setDimensionStrength(GravityClient *c, int d, double k);
    int addModifier(GravityClient *c, std::uint32_t targets, int priority, GravityModifierFn fn, void *user, GravityHandle *out);
    int addListener(GravityClient *c, std::uint32_t mask, GravityEventFn fn, void *user, GravityHandle *out);
    int commandOf(GravityClient *c, const char *line);
    std::vector<std::string> mods();

    // ---- from the menu
    void queue(const std::string &line, bool quiet = true); // a command of the owner; quiet = not typed by him
    std::string status();
    void save(bool force = false);
    std::function<void(const std::vector<Line> &)> onLines;
    std::function<std::pair<float, float>()> screenSize;
    std::string hooks; // what was installed

private:
    friend struct Ruler;
    struct Pull { Dir dir; double at{}; };
    struct Turned { Quat q; double at{}; };
    struct Look { Vec3 feet; Quat frame; double h; }; // how someone is drawn

    [[nodiscard]] bool own() const { return settings.enabled && now() - mServerSeen < 2 && mLocalId != 0; }
    [[nodiscard]] bool ready() const { return own() && mLoaded; }
    [[nodiscard]] bool onClient() const { return std::this_thread::get_id() == mClientThread; }
    Being &being(long long id) { return mBeings[id]; }
    Body body(Actor *p);
    void write(Actor *p);
    Vec3 uprightPlace(double wide, double tall);
    void dress(Actor *p);
    double roomBehind(const Vec3 &eye, const Quat &view, double far);
    std::optional<Look> look(Actor *a, double alpha);
    void ownerTick(Actor *p);
    void worldTick(Actor *owner);
    void pull(Actor *a, Dir d, double strength);
    void run(const std::string &line, Actor *player, bool quiet = false);
    void loadWorld();
    void saveWorld();
    void outlines(const char *cam);
    [[nodiscard]] bool wantsOutlines() const;
    void checkFields(Actor *player);
    void tell(Actor *player, const std::string &text);
    std::optional<CommandHost::Aim> aim(Actor *player);
    static Actor *find(void *level, long long id) { return level && id ? slot<Actor *>(level, 0x1f8, id, false) : nullptr; }

    // API
    std::shared_ptr<GravityClient> client(GravityClient *c);
    void adjust(Force &f, long long id, Actor *a, bool local, int dimension, const Vec3 &feet, const Vec3 &center); // overrides, then modifiers
    void emit(int type, long long entity, const std::string &source = {}, double value = 0, Dir was = Dir::Down, Dir is = Dir::Down, double k0 = 1, double k1 = 1, const Vec3 &at = {});
    void dropWorld();                      // everything that ends with a world
    int movable(long long id);             // GRAVITY_OK when gravity and speed of this one can be changed
    void snapshot(Actor *owner);

    std::filesystem::path mDir;
    // client
    std::thread::id mClientThread;
    Actor *mLocal{};
    void *mLevel{};
    std::atomic<long long> mLocalId{};
    std::uint64_t mLocalRuntime{};
    int mDimension{};
    Mover me;
    Blocks mBlocks;
    bool mMoving{}, mTeleported{};
    Vec3f mWritten{};          // the game's place of the player as this mod left it
    double mLeft{}, mForward{};
    bool mJump{}, mSneak{}, mRise{}, mSink{}, mCrawl{}, mDrySwim{};
    Gait mGait;
    std::string mZone, mLeftZone;
    Force mHold;
    int mHoldTicks{}, mLeftZoneTicks{};
    bool mDrawn{}, mGrounded{true};
    double mAlpha{}, mTickedAt{};
    double mThirdDistance = 4;
    struct Shown { Vec3 eye, offEye; Quat frame, offFrame; double at = -9; bool moving{}; } mShown;
    double mShakeSeen{}, mLiquidSeen{};
    long mForced{}, mTicks{}, mFramesHere{}, mFramesElsewhere{}, mCrawls{};
    std::map<long long, Turned> mTurned;
    // server
    std::atomic<double> mServerSeen{-100};
    std::thread::id mServerThread;
    void *mServerLevel{};
    StateVector *mServerState{};
    Actor *mServerHost{};      // compared, only used inside its own tick
    std::map<long long, double> mPlayers; // unique id, last tick
    std::map<long long, Being> mBeings;
    std::map<long long, Pull> mPulls;
    Zones mZones;
    Fields mFields;
    std::optional<Dir> mAnchor;            // in one of the owner's hands
    std::map<long long, double> mTaps;
    long mServerTicks{};
    bool mShowZones{};
    std::vector<std::pair<std::string, bool>> mQueue;
    double mHurt{}, mFallen{};
    // world file
    std::string mWorld, mNote;
    bool mLoaded{}, mDirty{};
    double mSaved{};
    // API
    std::map<GravityClient *, std::shared_ptr<GravityClient>> mClients;
    std::vector<Override> mOverrides;      // the newest last
    std::vector<Modifier> mModifiers;      // by priority
    std::vector<Listener> mListeners;
    std::vector<Event> mEvents;
    std::map<long long, Vec3> mPushes;
    std::vector<Seen> mSeen;
    double mSeenAsked = -100;
    std::map<long long, std::pair<Dir, double>> mTold; // what listeners know about entities
    std::uint64_t mNextId = 1;
    int mNextClient = 1, mFixedState = GRAVITY_STATE_WAITING, mToldState = -1;
    std::string mFixedText = "Waiting for the game.";
    std::string mSource = "own";           // what listeners know about the player
    Dir mToldDir = Dir::Down;
    double mToldStrength = 1;
    bool mOpen{};
};
Runtime &runtime();
const GravityApi *table();
/// Puts the hooks in; `report` tells how it went. False: the game is untouched.
bool installHooks(std::string &report);
} // namespace gravityapi::runtime
