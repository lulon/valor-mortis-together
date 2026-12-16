/* Generated from the installed MinotaurCore.hpp FGameplayAttributeData fields. */
typedef struct AttrFieldSpec { const char* name; uint16_t offset; } AttrFieldSpec;
typedef struct AttrSetSpec { const wchar_t* class_wide; const char* class_name; int class_id; void* object; int slot; uint16_t object_size; const AttrFieldSpec* fields; uint16_t field_count; } AttrSetSpec;

static const AttrFieldSpec g_fields_BloodAttributeSet[] = {
    {"BloodPoints", 0x30},
    {"MaxBloodPoints", 0x40},
    {"BloodPointsGainMultiplier", 0x50},
    {"BloodPointsWeakpointNephtoMultiplier", 0x60},
    {"BloodPointsMultiplierForNephtoShield", 0x70},
    {"RegenBloodPoints", 0x80},
    {"MaxRegenBloodPoints", 0x90},
};

static const AttrFieldSpec g_fields_CharacterProgressionAttributeSet[] = {
    {"PlayerCharacterLevel", 0x30},
    {"VigorLevel", 0x40},
    {"EnduranceLevel", 0x50},
    {"MindLevel", 0x60},
};

static const AttrFieldSpec g_fields_CurrencyAttributeSet[] = {
    {"Gold", 0x30},
    {"GoldGainMultiplier", 0x40},
};

static const AttrFieldSpec g_fields_ExpAttributeSet[] = {
    {"ExpPoints", 0x30},
    {"ExpMultiplier", 0x40},
    {"PreviousExpPoints", 0x50},
};

static const AttrFieldSpec g_fields_FlasksAttributeSet[] = {
    {"HealingFlasks", 0x30},
    {"HealingFlasksMax", 0x40},
    {"HealingFlasksPower", 0x50},
    {"RegenLastFlaskPercent", 0x60},
    {"RegenLastFlaskDamageConversionMod", 0x70},
};

static const AttrFieldSpec g_fields_HealthAndResistancesAttributeSet[] = {
    {"Health", 0x30},
    {"MaxHealth", 0x40},
    {"BonusHealth", 0x50},
    {"DamageMultiplier", 0x60},
    {"DamageIncoming", 0x70},
    {"MeleeResistance", 0x80},
    {"RangedResistance", 0x90},
    {"ExplosiveResistance", 0xA0},
    {"MagicResistance", 0xB0},
    {"StatusProgress", 0xC0},
    {"Ignite", 0xD0},
    {"Crystallization", 0xE0},
    {"Infection", 0xF0},
    {"IgniteResistance", 0x100},
    {"IgniteStatusResistance", 0x110},
    {"MaxIgnitedTime", 0x120},
    {"CurrentIgnitedTime", 0x130},
    {"CrystallizationResistance", 0x140},
    {"InfectionResistance", 0x150},
    {"KnockbackResistance", 0x160},
    {"BlockedDamagePoints", 0x170},
    {"BlockedDamagePointsMultiplier", 0x180},
    {"BlockedDamagePointsDurationMultiplier", 0x190},
    {"BlockedDamagePointsRestoreValueMultiplier", 0x1A0},
    {"BlockedDamagePointsCapacityMultiplier", 0x1B0},
    {"CrystallizationSegments", 0x1C0},
    {"HealingEffectivenessMultiplier", 0x1D0},
};

static const AttrFieldSpec g_fields_MeleeAttributeSet[] = {
    {"MeleeAttackCooldown", 0x30},
    {"MeleeRange", 0x40},
    {"IgniteDamage", 0x50},
    {"CrystallizationDamage", 0x60},
    {"InfectionDamage", 0x70},
    {"IgniteStatusIncrease", 0x80},
    {"CrystallizationStatusIncrease", 0x90},
    {"InfectionStatusIncrease", 0xA0},
    {"MeleeDamageMultiplier", 0xB0},
    {"ParryWindowAdjustment", 0xC0},
    {"TimeBlockActivated", 0xD0},
    {"BlockMaxAngle", 0xE0},
    {"MeleeGainNephtoMultiplier", 0xF0},
    {"MeleeDamagePostureMultiplier", 0x100},
    {"ParryDamagePostureMultiplier", 0x110},
    {"MeleeDamageCriticalMultiplier", 0x120},
    {"MeleeVampPercent", 0x130},
    {"CritVampPercent", 0x140},
    {"CritVampFlat", 0x150},
    {"DamageWhenBlockingMultiplier", 0x160},
    {"HeadshotDamageMultiplier", 0x170},
};

static const AttrFieldSpec g_fields_MovementAttributeSet[] = {
    {"MaxWalkingSpeed", 0x30},
    {"MaxWalkingInCrouchSpeed", 0x40},
    {"Acceleration", 0x50},
    {"JumpZVelocity", 0x60},
    {"JumpXYVelocityMultiplier", 0x70},
    {"AnimationTimeDilation", 0x80},
    {"RotationRateModifier", 0x90},
    {"ForwardMoveInputModifier", 0xA0},
    {"RightMoveInputModifier", 0xB0},
};

static const AttrFieldSpec g_fields_PostureAttributeSet[] = {
    {"CurrentPostureValue", 0x30},
    {"PostureValue", 0x40},
    {"PostureResetDelayTime", 0x50},
    {"PostureRecoveryRatePerSecond", 0x60},
    {"BlockedPostureDamageMultiplier", 0x70},
};

static const AttrFieldSpec g_fields_RangedAttributeSet[] = {
    {"PistolAmmo", 0x30},
    {"MaxPistolAmmo", 0x40},
    {"PistolAmmoInClip", 0x50},
    {"MaxPistolAmmoInClip", 0x60},
    {"PistolDropChanceMultiplier", 0x70},
    {"BlunderbussAmmo", 0x80},
    {"MaxBlunderbussAmmo", 0x90},
    {"BlunderbussAmmoInClip", 0xA0},
    {"MaxBlunderbussAmmoInClip", 0xB0},
    {"BlunderbussDropChanceMultiplier", 0xC0},
    {"RifleAmmo", 0xD0},
    {"MaxRifleAmmo", 0xE0},
    {"RifleAmmoInClip", 0xF0},
    {"MaxRifleAmmoInClip", 0x100},
    {"RifleDropChanceMultiplier", 0x110},
    {"EnemyAmmoInClip", 0x120},
    {"MaxEnemyAmmoInClip", 0x130},
    {"WeaponDamage", 0x140},
    {"WeaponPostureDamage", 0x150},
    {"ReloadTime", 0x160},
    {"Cooldown", 0x170},
    {"RangedDamageMultiplier", 0x180},
    {"TimeShieldActivated", 0x190},
    {"WindowForShieldPerfectParry", 0x1A0},
    {"ShieldDeflectAngle", 0x1B0},
    {"VulnerablePointDamageMultiplier", 0x1C0},
    {"AmmoDropChanceMultiplier", 0x1D0},
    {"HeadshotDamageMultiplier", 0x1E0},
    {"PistolAmmoRefillIncreasement", 0x1F0},
    {"SpecialAmmoRefillIncreasement", 0x200},
};

static const AttrFieldSpec g_fields_SpellsAttributeSet[] = {
    {"SpellsDamageMultiplier", 0x30},
    {"StatusIncreasementMultiplier", 0x40},
    {"SpellsCostDecreasementMultiplier", 0x50},
    {"SpellVampPercent", 0x60},
};

static const AttrFieldSpec g_fields_StaminaAttributeSet[] = {
    {"Stamina", 0x30},
    {"MaxStamina", 0x40},
    {"MinStamina", 0x50},
    {"StaminaRegeneration", 0x60},
    {"StaminaRegenerationMultiplier", 0x70},
    {"StaminaCooldownIncreasement", 0x80},
    {"StaminaBlockCostMultiplier", 0x90},
    {"StaminaDodgeCostMultiplier", 0xA0},
    {"StaminaConsecutiveDodgeCostMultiplier", 0xB0},
    {"LastDodgeTime", 0xC0},
    {"StaminaMeleeCostMultiplier", 0xD0},
};

static AttrSetSpec g_attr_sets[] = {
    {L"BloodAttributeSet", "BloodAttributeSet", 0, 0, -1, 0xA0, g_fields_BloodAttributeSet, 7},
    {L"CharacterProgressionAttributeSet", "CharacterProgressionAttributeSet", 0, 0, -1, 0x70, g_fields_CharacterProgressionAttributeSet, 4},
    {L"CurrencyAttributeSet", "CurrencyAttributeSet", 0, 0, -1, 0x50, g_fields_CurrencyAttributeSet, 2},
    {L"ExpAttributeSet", "ExpAttributeSet", 0, 0, -1, 0x60, g_fields_ExpAttributeSet, 3},
    {L"FlasksAttributeSet", "FlasksAttributeSet", 0, 0, -1, 0x80, g_fields_FlasksAttributeSet, 5},
    {L"HealthAndResistancesAttributeSet", "HealthAndResistancesAttributeSet", 0, 0, -1, 0x228, g_fields_HealthAndResistancesAttributeSet, 27},
    {L"MeleeAttributeSet", "MeleeAttributeSet", 0, 0, -1, 0x180, g_fields_MeleeAttributeSet, 21},
    {L"MovementAttributeSet", "MovementAttributeSet", 0, 0, -1, 0xC0, g_fields_MovementAttributeSet, 9},
    {L"PostureAttributeSet", "PostureAttributeSet", 0, 0, -1, 0x80, g_fields_PostureAttributeSet, 5},
    {L"RangedAttributeSet", "RangedAttributeSet", 0, 0, -1, 0x210, g_fields_RangedAttributeSet, 30},
    {L"SpellsAttributeSet", "SpellsAttributeSet", 0, 0, -1, 0x70, g_fields_SpellsAttributeSet, 4},
    {L"StaminaAttributeSet", "StaminaAttributeSet", 0, 0, -1, 0xE0, g_fields_StaminaAttributeSet, 11},
};
#define ATTR_SET_COUNT 12
