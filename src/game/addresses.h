#pragma once
#include <cstdint>
#include <utility>

// Throttle.exe build 1.1.891868. Addresses are before relocation.
namespace addr {
constexpr uint32_t kImageBase = 0x400000;
constexpr uint32_t kTimestamp = 0x59827c66;
constexpr uint32_t kImageSize = 0x7c7000;

constexpr uint32_t kRoom = 0xb148e0;
constexpr uint32_t kVarsPointer = 0xb14214;  // holds a run-time pointer
constexpr uint32_t kFlagsPointer = 0xb14210;
constexpr uint32_t kClassesPointer = 0xb14224;     // 32 bits per object
constexpr uint32_t kTableDirectory = 0xb149c0 + 7 * 4;  // pointer to a list of table pointers
constexpr uint32_t kTableHeader = 8;               // before type, row length, rows, values
constexpr int kTableOfBytes = 4;
constexpr uint32_t kActorRoom = 0xb13ca0;    // byte per actor
constexpr uint32_t kActorX = 0xb13c20;       // word per actor
constexpr uint32_t kActorY = 0xb13be0;       // word per actor
constexpr uint32_t kActorCostume = 0xb13c60;  // word per actor
constexpr int kActorCount = 32;

constexpr uint32_t kFightBen = 0xa60c98;
constexpr uint32_t kFightFoe = 0xa61d00;
constexpr uint32_t kFightRider = 0xa61fe0;    // already set while the rider is only in sight
constexpr uint32_t kRoadScene = 0xa609f4;     // which part of a bike ride is running
constexpr int kFightScenes[] = {3, 13, 21};
constexpr uint32_t kTaunt = 0xaf1938;         // pointer, not 0 while a rider shouts something; 8 bytes on, another
constexpr int kRoadRoom = 13;
constexpr uint32_t kKeyHeld = 0x52fbe0;       // (key) for the scripts: whether it is down
constexpr int kKeyLeft = 331, kKeyRight = 333;
constexpr uint32_t kBenWeapon = 0xa60cf4, kBenCarries = 0xa60cf8;  // eight ints, 1 = he has it
constexpr uint32_t kChosenWeapon = 0xa609dc;  // in the picture in the corner
constexpr uint32_t kBenOnRoad = 0xa60cb4;     // 0 to 320
constexpr uint32_t kFoeArm = 0xa61dbc;        // what the opponent's arm is doing
constexpr int kHand = 6;
constexpr uint32_t kRidePart = 0x6d10e0;      // (part, pointer, film, ...) starts a part of a ride
constexpr uint32_t kShowIcon = 0x70a3e0;      // (icon, x, y) on every picture where it can be seen
constexpr uint32_t kCaveIconFrom = 0x6e498c;  // where the call for the cave's arrow comes back to
constexpr uint32_t kMouseState = 0x53aab0;    // (x, y, left button, right button), on every picture
constexpr uint32_t kMineRoadCue = 0x6e4b10;   // the fifth of its 7 arguments points to words from the film
constexpr int kEdgeCue = 5, kEdgeCueKind = 13, kEdgeLeft = 12, kEdgeRight = 10;
constexpr uint32_t kRiderDamage = 0x00;
constexpr uint32_t kRiderMaxDamage = 0x04;
constexpr uint32_t kRiderX = 0x1C;
constexpr uint32_t kRiderWeapon = 0x5C;

constexpr uint32_t kSpeakLine = 0x6d9be0;
constexpr uint32_t kPlayFilm = 0x6d76f0;   // (kind, name); comes back when the film is over
constexpr uint32_t kFilmLine = 0x7d3b00;   // (texts of a film, number, 1 for the translated line)
constexpr uint32_t kDrawText = 0x6d7460;   // (text, the same text, lettering, color, x, y, centered, not the closing credits), on every picture
constexpr int kClosingCredits = 153;       // a room
constexpr uint32_t kSpeakText = 0xb0a354;   // pointer
constexpr uint32_t kSpeakActor = 0xb0a358;  // byte
constexpr uint32_t kLoadSpeechTable = 0x5383c0;
constexpr uint32_t kLanguageField = 8;  // offset in the localization object

// Menus. While one fades in or out, it passes here on each update, itself in ecx.
constexpr uint32_t kMenuUpdate = 0x5861c0;
constexpr uint32_t kOpenCredits = 0x57e960;  // the credits do not pass there, but here when they open, also in ecx
// The first field of a menu tells which one it is.
constexpr uint32_t kMainMenu = 0x91ab0c, kOptionsMenu = 0x91afe4, kControlsMenu = 0x91a594, kHowToMenu = 0x91a75c,
                   kSettingsMenu = 0x91b56c, kSaveLoadMenu = 0x91b1cc, kBonusMenu = 0x91a2fc, kConceptArtMenu = 0x91a464,
                   kJukeboxMenu = 0x91a8ac, kCreditsMenu = 0x91a65c, kMessageBox = 0x91af14;
// Highlights a control or takes the highlight off it: the control in ecx, one argument, 1 or 0. The game calls it when a menu begins to take keys.
constexpr uint32_t kHighlightControl = 0x6a8020;
constexpr uint32_t kMenuRoot = 0x4c;         // its outermost control
constexpr uint32_t kMenuInUse = 0x94;        // byte, 1 while it takes keys
constexpr uint32_t kMenuHighlighted = 0x9c;  // a control
constexpr uint32_t kMainIsPause = 0xd8;
constexpr uint32_t kMainNoSavingSign = 0xbc;
constexpr uint32_t kHowToPage = 0xd8;
constexpr uint32_t kCreditsFinished = 0xb0;
constexpr uint32_t kSettingsList = 0xc0;     // the control that holds the rows
constexpr uint32_t kSaveLoadMode = 0x350;   // 0 saving, 1 loading
constexpr uint32_t kJukeboxHiFi = 0x618, kJukeboxList = 0x61c;  // 1 or 0; 0 songs, 1 commentary
// Controls: buttons, texts, sliders.
constexpr uint32_t kSlider = 0x9ae104, kBoxButton = 0x91af8c;
constexpr uint32_t kControlHighlighted = 0x1c;  // byte
constexpr uint32_t kControlShown = 0x1d;        // byte
constexpr uint32_t kControlFirstChild = 0x70;
constexpr uint32_t kControlNext = 0x78;         // the last child points back to the first
constexpr uint32_t kControlText = 0xa4 + 8;     // pointer to the characters
constexpr uint32_t kControlTextLength = 0xa4 + 4;  // uint16
constexpr uint32_t kSliderValue = 0x100;        // float; then lowest and highest
constexpr uint32_t kGameObject = 0xa6c038;      // pointer
constexpr uint32_t kCommentaryOn = 0x226c + 0x1d;  // byte in the game object

// What the game publishes for its own interface, once per picture.
constexpr uint32_t kBuildChoices = 0x7065e0;  // runs on the game's thread each time, itself in ecx
constexpr uint32_t kSnapshotFresh = 0xaf9e3c, kSnapshotNew = 0xaf9e48, kSnapshotOld = 0xaf9e4c;
constexpr uint32_t kHotspots = 0x70e4, kHotspotCount = 0x70f4, kHotspotSize = 0x114;
constexpr int kScreenSaver = 69;             // a room, after three minutes without a key
constexpr uint32_t kHotspotHidden = 0x0e;  // byte, 255 while the room does not show it
constexpr uint32_t kHotspotTouchable = 0x13, kHotspotName = 0x14;
constexpr uint32_t kChoices = 0x710c, kChoiceCount = 0x711c, kChoiceSize = 0x118;
constexpr uint32_t kInControl = 0x5d91;  // byte
constexpr int kUntouchableClass = 32, kExitClass = 28, kBen = 1;
constexpr int kClickScript = 55, kUsualClicks = 20, kChoiceClicks = 12;  // a variable, and its value in ordinary rooms
constexpr int kSafeNumbers = 458;  // a table; 6 is shown as 0
constexpr int kDialMode = 314, kDialClosed = 1;
// The crane: script variables, tables of 4 columns by 4 rows, and flags.
constexpr int kCraneRoom = 28, kMagnetColumn = 404, kMagnetRow = 405, kMagnetHeight = 408, kHeldCar = 409, kMeatCar = 392;
constexpr int kCellX = 415, kCellY = 416, kCarsLowest = 417, kCarLevels = 4, kCellColumns = 4, kCellRows = 4;
constexpr int kOnCraneGround = 95, kMeatGiven = 99, kMagnetPower = 103;
constexpr int kDog = 9, kLastCar = 21, kYardIds = 28100, kYardIdsWithDog = 28200;
// The Cavefish's ramp.
constexpr int kCurveRoom = 49, kCurveRamp = 258, kRampTied = 439, kRampDown = 239, kRampWon = 276, kPushingRamp = 176;  // the last is a costume
// The derby: tables by actor, a variable, and flags.
constexpr int kArena = 142, kInsideCar = 58, kSeenInCar = 460, kCarHeading = 467, kCarSpeed = 469, kCarStun = 474, kCarAir = 488;
constexpr int kLandedCar = 489, kDerbyOver = 198, kOrangeStalled = 253, kOnRampClass = 19;
struct Area {
  int left, top, right, bottom;
};
constexpr Area kLeftRamp{264, 200, 384, 272}, kRightRamp{880, 224, 952, 312};  // objects 644 and 639
// The stadium's floor after the derby. A place in each part of the wall where Ben can walk.
// Pieces of one thing that the game cuts up; each piece only passes the order on to the first.
constexpr struct {
  int id, same_as;
} kPieces[] = {{112, 110}, {113, 110}, {549, 550}};
// Places where the scripts only look whether Ben stands there. Anybody sees them; the game has no thing there to click on.
// flag: when they count, or -1 for always.
constexpr struct {
  int room, flag, id, x, y, width, height;
} kStandingPlaces[] = {{23, 40, 23159, 137, 128, 56, 11}, {25, -1, 25168, 104, 112, 46, 16}, {76, -1, 76013, 27, 230, 20, 43}};
constexpr int kTowerYard = 76, kTowerAlarm = 33;  // the flag is set when Ben touches the ladder, and cleared when he is caught
constexpr int kTurnstile = 297, kInTurnstile = 135;  // its floor is behind its foot
constexpr int kTrailer = 23, kPlatformWorks = 40, kPlatform = 23159;
constexpr int kStadium = 56, kChasingCar = 2, kWallParts = 374, kWallBurning = 376, kOnRoof = 299, kPanic = 204, kStadiumThings = 56000;
constexpr std::pair<int, int> kWallPlaces[] = {{17, 85}, {51, 75}, {77, 67}, {98, 62}, {114, 57}, {129, 52}, {151, 47}, {163, 44}, {194, 35}, {206, 32}};
// The minefield: a table of 25 columns by 12 rows. Of its values the mod may tell only these two, which are drawn on the ground.
constexpr int kMinefield = 95, kFieldTable = 447, kFieldTracks = 2, kFieldCrater = 3, kBoxOpen = 316, kBattery = 482, kFieldThings = 95100;
constexpr int kFirstBunny = 5, kLastBunny = 22, kFirstCarriedBunny = 471, kLastCarriedBunny = 480, kFirstBunnyOfAll = 286;
// The factory wall: four meters.
constexpr int kFactoryWall = 61, kWallOpen = 17, kFirstMeter = 499, kMeterBlack = 3, kFirstWall = 322, kLastWall = 327, kClickedX = 234;
constexpr int kFilmScreen = 1;  // empty and black: the game goes there to show a film
// The last chase: the truck's front, behind its cab, and the edge of the abyss.
constexpr int kTruckFront = 70, kTruckBack = 99, kAbyss = 174, kGrille = 372, kCane = 378, kFanStopped = 243, kCaneOut = 265, kCaneKept = 245, kGrilleOpenClass = 28, kHold = 234;
constexpr uint32_t kGiveOrder = 0x6dda50, kOrdersWaiting = 0xb0c200;
constexpr uint32_t kDrawPanel = 0x577730;  // draws the choices of a conversation; the panel is in ecx
constexpr uint32_t kChoicePanel = 0x9194bc;
constexpr uint32_t kPanelLines = 0x26c, kPanelLineCount = 0x27c;  // list of text controls
constexpr uint32_t kRunScript = 0x6dd360;  // number, two flags, 16 shorts
// The engine's verbs, which are also the choices of a conversation (120 to 128).
constexpr uint32_t kVerbs = 0xb14314, kVerbCount = 0xb0a44c, kVerbSize = 0x2c;
constexpr uint32_t kVerbX = 0xc, kVerbY = 0x10, kVerbWidth = 0x14, kVerbHeight = 0x18, kVerbActive = 0x1c;
constexpr uint32_t kVerbWords = 0xb149c0 + 8 * 4, kVerbWordsHeader = 0x14;  // pointer to a list of text pointers
constexpr uint32_t kCarriedList = 0xb14310, kCarriedLength = 0xb0a454, kOwners = 0xb1421c;

constexpr uint32_t kAsked = 0xaf9e98, kAskedLength = 199;  // text over the picture; empty when there is none
constexpr uint32_t kStartScene = 0xb0a3e4;    // short
constexpr uint32_t kSceneStartOn = 0xb0a3fc;  // int
}  // namespace addr
