#pragma once
// The colours of the window: some sets that are ready, one of the user's own, and from the six that can be chosen all the others. No
// window here.

#include "celere/celere.h"

namespace orbit {
using namespace celere;

enum class LookPart : u8 { Ground, Panel, Bar, Text, Muted, Waits, Count }; // terminals and files; the panels; the bars; what is read; what is said beside it; "ti aspetta"
constexpr u32 k_parts = static_cast<u32>(LookPart::Count);
struct Palette {
    u32 of[k_parts] = {}; // 0xRRGGBB
};
bool operator==(const Palette& a, const Palette& b);

struct ReadyPalette {
    const char* word; // in the session: it never changes
    const char* name;
    Palette colors;
};
constexpr u32 k_ready_palettes = 5;
extern const ReadyPalette k_ready[k_ready_palettes]; // the first is that of Celere, as it comes

struct LookChoice {
    u32 ready = 0;      // which of them...
    bool mine = false;  // ...or the user's own
    bool has_mine = false;
    Palette own;
};
const Palette& look_colors(const LookChoice& l);
void look_change(LookChoice* l, LookPart part, u32 color); // it becomes, or stays, the user's own: what is ready is never touched

void palette_apply(const Palette& p, ui::Theme* theme); // its colours only
bool palette_light(const Palette& p);

// How far apart two colours are to the eye that reads: 1, the same, to 21, black on white. Under 4,5 small words are hard.
f32 colors_apart(u32 a, u32 b);
enum class Reads : u8 { Well, Hardly, Not };
Reads palette_reads(const Palette& p, LookPart* worst); // `worst`: what does not (Text, Muted)

// Some to choose from, for that part: `column` 0 is grey, the others go round the hues. They suit a dark ground or a light one.
constexpr u32 k_hues = 13, k_tones = 5;
u32 suggested(LookPart part, bool light, u32 column, u32 row);

bool color_read(Str text, u32* color); // "#1a2b3c", "1a2b3c", "#abc"
usize look_write(const LookChoice& l, char* out, usize room);
bool look_read(Str line, LookChoice* l); // false: the line is not one of these

} // namespace orbit
