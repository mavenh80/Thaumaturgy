#pragma once

#include "Settings.h"

namespace DisenchantXpPatch
{
    REL::Relocation<std::uintptr_t> disFuncBase_Hook{ REL::RelocationID(50459, 51363) };
    bool                            InstallDisenchantHook();
    void                            AddDisenchantSkill(RE::PlayerCharacter* player, RE::ActorValue actorVal, float fAmount, RE::InventoryEntryData* item);

    struct DisenchantPatch : Xbyak::CodeGenerator
    {
        DisenchantPatch()
        {
            Xbyak::Label xpFuncLabel;
            Xbyak::Label returnLabel;

            mov(r9, r14);
            sub(rsp, 0x20);
            call(ptr[rip + xpFuncLabel]);
            add(rsp, 0x20);

            jmp(ptr[rip + returnLabel]);

            L(xpFuncLabel);
            dq(reinterpret_cast<std::uintptr_t>(AddDisenchantSkill));

            L(returnLabel);
            dq(disFuncBase_Hook.address() + 0xC0);
        }
    };

    inline RE::EnchantmentItem* GetItemEnchantment(RE::InventoryEntryData* item)
    {
        if (!item || !item->object) {
            return nullptr;
        }

        if (auto* enchantable = item->object->As<RE::TESEnchantableForm>(); enchantable && enchantable->formEnchanting) {
            return enchantable->formEnchanting;
        }

        if (item->extraLists) {
            for (auto* extraList : *item->extraLists) {
                if (extraList) {
                    if (auto* extraEnch = extraList->GetByType<RE::ExtraEnchantment>(); extraEnch && extraEnch->enchantment) {
                        return extraEnch->enchantment;
                    }
                }
            }
        }

        return nullptr;
    }

    void AddDisenchantSkill(RE::PlayerCharacter* player, RE::ActorValue actorVal, float fAmount, RE::InventoryEntryData* item)
    {
        if (!item || !item->object) {
            player->AddSkillExperience(actorVal, fAmount);
            return;
        }

        auto* enchantment = GetItemEnchantment(item);
        auto* baseEnchant = enchantment ? (enchantment->data.baseEnchantment ? enchantment->data.baseEnchantment : enchantment) : nullptr;

        if (item->object->GetFormType() == RE::FormType::Weapon) {
            float xpAmount = 1.0f;
            if (baseEnchant) {
                std::int32_t cost = baseEnchant->data.costOverride;
                xpAmount          = cost * Settings::fDisenchantingWeaponExpMult;
            }

            logger::debug("Disenchant weapon: Adding {} xp", xpAmount);

            player->AddSkillExperience(actorVal, xpAmount);
        }
        else if (item->object->As<RE::TESEnchantableForm>()) {
            float xpAmount = 1.0f;
            if (baseEnchant) {
                std::int32_t cost = baseEnchant->data.costOverride;
                xpAmount          = cost * Settings::fDisenchantingArmorExpMult;
            }

            logger::debug("Disenchant armor: Adding {} xp", xpAmount);

            player->AddSkillExperience(actorVal, xpAmount);
        }
        else {
            logger::debug("Not weapon or armor");
            player->AddSkillExperience(actorVal, fAmount);
        }
    }

    bool InstallDisenchantHook()
    {
        DisenchantPatch code;
        code.ready();

        auto& trampoline = SKSE::GetTrampoline();
        trampoline.write_branch<6>(disFuncBase_Hook.address() + 0xBA, trampoline.allocate(code));
        logger::debug("Disenchant hook installed");
        return true;
    }
}
