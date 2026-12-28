#include "PetSupply.hpp"

namespace win {
PetSupply &PetSupply::shared() {
    static PetSupply library;
    return library;
}
} // namespace win
