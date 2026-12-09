#pragma once
// Procedural character construction for both art styles. Every body is an SDF
// model on the shared 19-joint bind, plus rigid accessories (eyes, blades, antlers...).
#include "sdf.hpp"
#include "../motion/binds.hpp"
#include "../render/frame.hpp"

namespace wp {

enum class Hat : uint8_t { None, Beanie, Santa, Elf, Earmuffs, Hood, Crown, Headscarf, Cap, Bobble, Turban };
enum class Lower : uint8_t { Trousers, Skirt, Robe, Leggings, SnowPants, Dress };
enum class HairStyle : uint8_t { Short, Long, Ponytail, Bun, Bald, Curly, Bob };

struct Outfit {
    V3 skin = rgb(0xe8b896), hair = rgb(0x4a2e1e), eyes = rgb(0x3b5a7a);
    V3 coat = rgb(0x2a5d8f), coatTrim = rgb(0xf2efe8), trousers = rgb(0x2b2b33), boots = rgb(0x3a2a20);
    V3 hat = rgb(0xc8202e), hatTrim = rgb(0xf4f1ea), pompom = rgb(0xf4f1ea);
    V3 scarf = rgb(0xd8b23a), scarf2 = rgb(0xc8202e), mittens = rgb(0xc8202e);
    Hat hatKind = Hat::Beanie; Lower lower = Lower::Trousers; HairStyle hairStyle = HairStyle::Short;
    bool scarfOn = true, scarfTail = true, scarfStripes = true, mittensOn = true;
    bool coatLong = false, coatButtons = true, belt = false, beard = false, skates = false, whiteSkates = false;
    bool sweater = false;       // knit torso (no coat)
    bool hairStreak = false; V3 streak = rgb(0xc4161c);  // Claudia's red streak
    bool starClip = false;      // Claudia's gold star
    bool apron = false; V3 apronColor = rgb(0xf2efe8);
    bool aiSweater = false;     // Claudia's AI ugly Christmas sweater (procedural pattern)
    bool freckles = false, angular = false;
    float cellScale = 1, handSize = 1;        // <1 = finer polygonisation (hero characters)
    bool satchel = false; V3 satchelColor = rgb(0x6b4226);
    float girth = 1, headSize = 1, height = 1;
    uint32_t seed = 1;
};

struct ModelMesh { MeshData mesh; Bind bind; float hscale = 1; };

ModelMesh buildHuman(Body body, const Outfit& o, Style style, const Bind* bind = nullptr);
// Claudia (cast 7): https://claudia.gallery canon + her AI Christmas sweater.
// garment 0 = body (black leggings), 1 = black skirt overlay (cast 28), 2 = black snow pants overlay (cast 29).
ModelMesh buildClaudia(Style style, int garment = 0, const Bind* bind = nullptr);
Outfit claudiaOutfit();

struct BeastLook {
    V3 coat = rgb(0xf3efe4), belly = rgb(0xe4dccb), nose = rgb(0x1c1a1a);
    bool santaHat = false, sweater = false; V3 sweaterColor = rgb(0xc8202e), sweater2 = rgb(0x2f7a3c);
    bool antlers = false, harness = false, collarBells = false, redNose = false;
    uint32_t seed = 1;
};
ModelMesh buildBeast(Beast kind, const BeastLook& look, Style style, const Bind* bind = nullptr);

} // namespace wp
