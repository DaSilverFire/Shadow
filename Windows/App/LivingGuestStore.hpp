#pragma once
#include "PetFiles.hpp"

namespace win {
// Only the opaque token goes in the visit schedule. The original file and
// its path are never needed for a return visit.
class LivingGuestStore {
  public:
    static bool valid(const wstring &token);
    static wstring keep(const PetDraft &draft, const wstring &directory = {});
    static PetDraft open(const wstring &token, const wstring &directory = {});
    static bool remove(const wstring &token, const wstring &directory = {});
};
} // namespace win
