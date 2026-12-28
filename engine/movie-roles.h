// The roles of a movie: the pictures that the code of the Overture draws by name. Firmware ABI, docs/espmovie-format.md.
// A role keeps its number for ever. New roles are added at the end; a removed one leaves a gap. 0 is no role.
// studio/movie-roles.mjs has the same list for the exporter, and workshop/test/movie-roles.mjs checks that both agree.
// X(id, name in C, "name in the movie", kind): ART is a picture, PART a set of pieces of a fox, WORDS a list of words (joints, shades).
#pragma once
#define MOVIE_ROLES(X) \
  X(  1, curtains,              "curtains",               ART) \
  X(  2, cutiedot_asleep,       "cutiedot-asleep",        ART) \
  X(  3, cutiedot_faces,        "cutiedot-faces",         ART) \
  X(  4, cutiedot_front,        "cutiedot-front",         ART) \
  X(  5, cutiedot_play,         "cutiedot-play",          ART) \
  X(  6, cutiedot_poses,        "cutiedot-poses",         ART) \
  X(  7, cutiedot_pull,         "cutiedot-pull",          ART) \
  X(  8, cutiedot_ready,        "cutiedot-ready",         ART) \
  X(  9, cutiedot_walk,         "cutiedot-walk",          ART) \
  X( 10, dusk_clouds,           "dusk-clouds",            ART) \
  X( 11, dusk_peaks,            "dusk-peaks",             ART) \
  X( 12, dusk_sky,              "dusk-sky",               ART) \
  X( 13, effects,               "effects",                ART) \
  X( 14, frame_face,            "frame-face",             ART) \
  X( 15, frame_text,            "frame-text",             ART) \
  X( 16, friend_bass,           "friend-bass",            ART) \
  X( 17, friend_cello,          "friend-cello",           ART) \
  X( 18, friend_cymbal,         "friend-cymbal",          ART) \
  X( 19, friend_drum,           "friend-drum",            ART) \
  X( 20, friend_faces,          "friend-faces",           ART) \
  X( 21, friend_harp,           "friend-harp",            ART) \
  X( 22, friend_horn,           "friend-horn",            ART) \
  X( 23, friend_trumpet,        "friend-trumpet",         ART) \
  X( 24, friend_violin,         "friend-violin",          ART) \
  X( 25, gate,                  "gate",                   ART) \
  X( 26, ground,                "ground",                 ART) \
  X( 27, heavens,               "heavens",                ART) \
  X( 28, hider,                 "hider",                  ART) \
  X( 29, hill,                  "hill",                   ART) \
  X( 30, hills_day,             "hills-day",              ART) \
  X( 31, kouzy_asleep,          "kouzy-asleep",           ART) \
  X( 32, kouzy_back,            "kouzy-back",             ART) \
  X( 33, kouzy_creep,           "kouzy-creep",            ART) \
  X( 34, kouzy_faces,           "kouzy-faces",            ART) \
  X( 35, kouzy_front,           "kouzy-front",            ART) \
  X( 36, kouzy_hop,             "kouzy-hop",              ART) \
  X( 37, kouzy_idle,            "kouzy-idle",             ART) \
  X( 38, kouzy_jump,            "kouzy-jump",             ART) \
  X( 39, kouzy_look,            "kouzy-look",             ART) \
  X( 40, kouzy_play,            "kouzy-play",             ART) \
  X( 41, kouzy_poses,           "kouzy-poses",            ART) \
  X( 42, kouzy_pull,            "kouzy-pull",             ART) \
  X( 43, kouzy_ready,           "kouzy-ready",            ART) \
  X( 44, kouzy_scare,           "kouzy-scare",            ART) \
  X( 45, kouzy_sights,          "kouzy-sights",           ART) \
  X( 46, kouzy_solo,            "kouzy-solo",             ART) \
  X( 47, kouzy_stroll,          "kouzy-stroll",           ART) \
  X( 48, kouzy_walk,            "kouzy-walk",             ART) \
  X( 49, letters,               "letters",                ART) \
  X( 50, logo,                  "logo",                   ART) \
  X( 51, mountains,             "mountains",              ART) \
  X( 52, near,                  "near",                   ART) \
  X( 53, note,                  "note",                   ART) \
  X( 54, notes,                 "notes",                  ART) \
  X( 55, paw,                   "paw",                    ART) \
  X( 56, sea,                   "sea",                    ART) \
  X( 57, sky_night,             "sky-night",              ART) \
  X( 58, stage,                 "stage",                  ART) \
  X( 59, thing_bough,           "thing-bough",            ART) \
  X( 60, thing_boulder,         "thing-boulder",          ART) \
  X( 61, thing_bush,            "thing-bush",             ART) \
  X( 62, thing_cherry,          "thing-cherry",           ART) \
  X( 63, thing_fence,           "thing-fence",            ART) \
  X( 64, thing_fern,            "thing-fern",             ART) \
  X( 65, thing_fireflies,       "thing-fireflies",        ART) \
  X( 66, thing_flower,          "thing-flower",           ART) \
  X( 67, thing_lily,            "thing-lily",             ART) \
  X( 68, thing_log,             "thing-log",              ART) \
  X( 69, thing_mushroom,        "thing-mushroom",         ART) \
  X( 70, thing_mushrooms,       "thing-mushrooms",        ART) \
  X( 71, thing_oak,             "thing-oak",              ART) \
  X( 72, thing_pine,            "thing-pine",             ART) \
  X( 73, thing_reeds,           "thing-reeds",            ART) \
  X( 74, thing_rock,            "thing-rock",             ART) \
  X( 75, thing_sign,            "thing-sign",             ART) \
  X( 76, thing_stump,           "thing-stump",            ART) \
  X( 77, thing_tree,            "thing-tree",             ART) \
  X( 78, thing_twisted,         "thing-twisted",          ART) \
  X( 79, tiles,                 "tiles",                  ART) \
  X( 80, together,              "together",               ART) \
  X( 81, trees_pink,            "trees-pink",             ART) \
  X( 82, twilight_bay,          "twilight-bay",           ART) \
  X( 83, voice,                 "voice",                  ART) \
  X( 84, wood_far,              "wood-far",               ART) \
  X( 85, wood_floor,            "wood-floor",             ART) \
  X( 86, wood_gate,             "wood-gate",              ART) \
  X( 87, wood_mid,              "wood-mid",               ART) \
  X( 88, wood_trees,            "wood-trees",             ART) \
  X( 89, woodland_stage,        "woodland-stage",         ART) \
  X( 90, kouzy_head,            "kouzy-head",             PART) \
  X( 91, kouzy_tail,            "kouzy-tail",             PART) \
  X( 92, kouzy_halo,            "kouzy-halo",             PART) \
  X( 93, kouzy_trot_body,       "kouzy-trot-body",        PART) \
  X( 94, cutiedot_head,         "cutiedot-head",          PART) \
  X( 95, kouzy_run_head,        "kouzy-run-head",         PART) \
  X( 96, kouzy_run_tail,        "kouzy-run-tail",         PART) \
  X( 97, kouzy_run_halo,        "kouzy-run-halo",         PART) \
  X( 98, kouzy_run_scarf,       "kouzy-run-scarf",        PART) \
  X( 99, kouzy_run_legs,        "kouzy-run-legs",         PART) \
  X(100, kouzy_flee_head,       "kouzy-flee-head",        PART) \
  X(101, kouzy_flee_halo,       "kouzy-flee-halo",        PART) \
  X(102, kouzy_flee_drops,      "kouzy-flee-drops",       PART) \
  X(103, cutiedot_run_head,     "cutiedot-run-head",      PART) \
  X(104, cutiedot_run_drops,    "cutiedot-run-drops",     PART) \
  X(105, kouzy_slope_heads,     "kouzy-slope-heads",      PART) \
  X(106, kouzy_slope_legs,      "kouzy-slope-legs",       PART) \
  X(107, kouzy_up_tail,         "kouzy-up-tail",          PART) \
  X(108, kouzy_up_scarf,        "kouzy-up-scarf",         PART) \
  X(109, kouzy_up_halo,         "kouzy-up-halo",          PART) \
  X(110, cutiedot_up_head,      "cutiedot-up-head",       PART) \
  X(111, kouzy_down_tail,       "kouzy-down-tail",        PART) \
  X(112, kouzy_down_scarf,      "kouzy-down-scarf",       PART) \
  X(113, kouzy_down_halo,       "kouzy-down-halo",        PART) \
  X(114, cutiedot_down_head,    "cutiedot-down-head",     PART) \
  X(115, kouzy_trot_joints,     "kouzy-trot-joints",      WORDS) \
  X(116, cutiedot_shades,       "cutiedot-shades",        WORDS) \
  X(117, kouzy_run_joints,      "kouzy-run-joints",       WORDS) \
  X(118, kouzy_flee_joints,     "kouzy-flee-joints",      WORDS) \
  X(119, cutiedot_run_joints,   "cutiedot-run-joints",    WORDS) \
  X(120, kouzy_up_joints,       "kouzy-up-joints",        WORDS) \
  X(121, kouzy_down_joints,     "kouzy-down-joints",      WORDS)
#define MOVIE_ROLE_COUNT 122u                          // with 0, which is none
