// lang.h - the game's own text (UI/LANGUAGE/*.BNDL), used for race names.
#pragma once

namespace lang {

bool load(const char* file);              // read one language bundle (0001.BNDL = English)
bool get(unsigned id, char* out, int outSize);   // UTF-8 text for a string id

}  // namespace lang
