#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/Module/ContainerSwallowRule.h"

Bool ContainerSwallowRule::swallowsContents(const DamageInfoInput& containerDeath) const {
    return containerDeath.m_deathType == DEATH_SWALLOWED;
}

DamageInfoInput ContainerSwallowRule::contentsDeath(const DamageInfoInput& containerDeath, Real maxHealth) const {
    DamageInfoInput contentsDeath;
    contentsDeath.m_sourceID = containerDeath.m_sourceID;
    contentsDeath.m_sourceTemplate = containerDeath.m_sourceTemplate;
    contentsDeath.m_sourcePlayerMask = containerDeath.m_sourcePlayerMask;
    contentsDeath.m_damageType = DAMAGE_UNRESISTABLE;
    contentsDeath.m_deathType = DEATH_SWALLOWED;
    contentsDeath.m_amount = maxHealth;
    contentsDeath.m_kill = TRUE;
    return contentsDeath;
}
