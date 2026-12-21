#include "SourceModule.h"
#include "BirdsWings.h"
#include "AnimalMovement.h"
#include "HumanFoley.h"
#include "InsectsOrganisms.h"
#include "WaterFluid.h"
#include "WindAir.h"
#include "EarthVegetation.h"
#include "AbstractOrganic.h"

namespace natura
{
std::unique_ptr<SourceGenerator> createSourceGenerator (int sourceIndex)
{
    switch (sourceIndex)
    {
        case 0: return std::make_unique<BirdsWings>();
        case 1: return std::make_unique<AnimalMovement>();
        case 2: return std::make_unique<HumanFoley>();
        case 3: return std::make_unique<InsectsOrganisms>();
        case 4: return std::make_unique<WaterFluid>();
        case 5: return std::make_unique<WindAir>();
        case 6: return std::make_unique<EarthVegetation>();
        default: return std::make_unique<AbstractOrganic>();
    }
}
} // namespace natura
