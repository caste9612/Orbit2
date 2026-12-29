#pragma once
// Which notices, and where: a page of the settings. And the sign in the title bar while there is to be none.

#include "notices.h"

namespace orbit {

bool notices_page(NoticeChoices* c); // changed
f32 quiet_sign_width(const NoticeChoices& c);
bool quiet_sign(NoticeChoices* c); // a click takes the silence away; changed

} // namespace orbit
