#include "UI/BattleText.h"
#include "Internationalization/StringTableCore.h"
#include "Internationalization/StringTableRegistry.h"
#include "Misc/Paths.h"

FName BattleText::TableId()
{
	return FName(TEXT("BattleUI"));
}

void BattleText::RegisterStringTable()
{
	if (FStringTableRegistry::Get().FindStringTable(TableId()).IsValid())
	{
		return;
	}
	LOCTABLE_FROMFILE_GAME("BattleUI", "BattleUI", "Localization/StringTables/BattleUI.csv");
}

bool BattleText::HasKey(const TCHAR* Key)
{
	if (Key == nullptr || *Key == TEXT('\0'))
	{
		return false;
	}
	RegisterStringTable();
	const FStringTableConstPtr Table = FStringTableRegistry::Get().FindStringTable(TableId());
	return Table.IsValid() && Table->FindEntry(FTextKey(Key)).IsValid();
}

FText BattleText::Get(const TCHAR* Key)
{
	RegisterStringTable();
	return FText::FromStringTable(TableId(), FTextKey(Key ? Key : TEXT("")));
}

FText BattleText::Format(const TCHAR* Key, FFormatOrderedArguments Args)
{
	return FText::Format(FTextFormat(Get(Key)), MoveTemp(Args));
}

const TArray<const TCHAR*>& BattleText::AllKeys()
{
	static const TArray<const TCHAR*> Keys = {
		TEXT("Cmd_Attack"),
		TEXT("Cmd_AscendedStrike"),
		TEXT("Cmd_Defend"),
		TEXT("Cmd_Item"),
		TEXT("Cmd_Ascend"),
		TEXT("Cmd_Magic"),
		TEXT("Prompt_ChooseCommand"),
		TEXT("Prompt_ChooseTarget"),
		TEXT("Prompt_ChooseItem"),
		TEXT("Prompt_ChooseAlly"),
		TEXT("Prompt_ChooseSpell"),
		TEXT("Prompt_Strike"),
		TEXT("Result_Perfect"),
		TEXT("Result_Good"),
		TEXT("Result_Miss"),
		TEXT("Result_Counter"),
		TEXT("Result_Hit"),
		TEXT("Result_Heal"),
		TEXT("Result_Weak"),
		TEXT("Result_Resist"),
		TEXT("Result_RestoreMP"),
		TEXT("Popup_Revived"),
		TEXT("Label_HP"),
		TEXT("Label_MP"),
		TEXT("Label_SP"),
		TEXT("Label_TurnOrder"),
		TEXT("Label_Ascended"),
		TEXT("Label_Defending"),
		TEXT("Label_PowerUp"),
		TEXT("Label_MasteryUp"),
		TEXT("Label_DialHits"),
		TEXT("Victory_Title"),
		TEXT("Victory_XP"),
		TEXT("Victory_PlayAgain"),
		TEXT("Victory_NextEncounter"),
		TEXT("Victory_CampParty"),
		TEXT("Victory_Replay"),
		TEXT("Victory_LevelUp"),
		TEXT("Victory_StatGains"),
		TEXT("Victory_ChainUnlock"),
		TEXT("Victory_SpellUnlock"),
		TEXT("Victory_MasteryUp"),
		TEXT("Victory_DropItem"),
		TEXT("Victory_PouchFull"),
		TEXT("Defeat_Title"),
		TEXT("Defeat_Retry"),
		TEXT("Defeat_CampParty"),
		TEXT("Options_Title"),
		TEXT("Options_TimingAssist"),
		TEXT("Options_AutoStrike"),
		TEXT("Options_AudioBeatGuide"),
		TEXT("Options_AscendCinematics"),
		TEXT("Options_CineFull"),
		TEXT("Options_CineShort"),
		TEXT("Options_CineOff"),
		TEXT("Options_MusicVolume"),
		TEXT("Options_SfxVolume"),
		TEXT("Options_PercentValue"),
		TEXT("Options_Latency"),
		TEXT("Options_LatencyValue"),
		TEXT("Options_Calibrate"),
		TEXT("Options_RetreatToCamp"),
		TEXT("Options_Close"),
		TEXT("Options_On"),
		TEXT("Options_Off"),
		TEXT("Calib_Title"),
		TEXT("Calib_Instructions"),
		TEXT("Calib_Result"),
		TEXT("Calib_NeedMore"),
		TEXT("Calib_Apply"),
		TEXT("Calib_Retry"),
		TEXT("Camp_Title"),
		TEXT("Camp_Tab_Party"),
		TEXT("Camp_Tab_Pouch"),
		TEXT("Camp_Tab_Encounters"),
		TEXT("Camp_Tab_SaveLoad"),
		TEXT("Camp_RestButton"),
		TEXT("Camp_RestDone"),
		TEXT("Camp_SavedSlot"),
		TEXT("Camp_LoadedSlot"),
		TEXT("Camp_NewCampaign"),
		TEXT("Camp_SlotEmpty"),
		TEXT("Camp_Cleared"),
		TEXT("Camp_Locked"),
		TEXT("Camp_Equipped"),
		TEXT("Camp_UnlocksAtLv"),
		TEXT("Camp_Save"),
		TEXT("Camp_Load"),
		TEXT("Camp_SlotLabel"),
		TEXT("Camp_PouchCapacity"),
		TEXT("Camp_HeroRow"),
		TEXT("Camp_HeroStats"),
		TEXT("Camp_ChainMastery"),
		TEXT("Camp_ChainMasteryNext"),
		TEXT("Camp_ItemRow"),
		TEXT("Camp_ItemHealTarget"),
		TEXT("Camp_ItemRestoreMPTarget"),
		TEXT("Camp_SpellsHeader"),
		TEXT("Camp_SpellLocked"),
		TEXT("Camp_RestDetail"),
		TEXT("Camp_EncounterRow"),
		TEXT("Camp_ActiveEncounter"),
		TEXT("Camp_SlotSummary"),
		TEXT("Camp_LoadFailed"),
		TEXT("Camp_NewCampaignDone"),
		TEXT("Camp_EquippedChain"),
		TEXT("Camp_UsedItem"),
		TEXT("Camp_FooterHints"),
		TEXT("Hint_Confirm"),
		TEXT("Hint_Back"),
		TEXT("Hint_Strike"),
		TEXT("Hint_Options"),
		TEXT("Hint_Navigate"),
		TEXT("Hint_SkipCinematic"),
		TEXT("Field_Zone_Forecourt"),
		TEXT("Field_Zone_OuterSteps"),
		TEXT("Field_Zone_Colonnade"),
		TEXT("Field_Zone_InnerDais"),
		TEXT("Field_ControlsHint"),
		TEXT("Field_Threat_Safe"),
		TEXT("Field_Threat_Low"),
		TEXT("Field_Threat_Rising"),
		TEXT("Field_Threat_Imminent"),
		TEXT("Field_Prompt_Shrine"),
		TEXT("Field_Prompt_Reliquary"),
		TEXT("Field_Prompt_Guardian"),
		TEXT("Field_Prompt_GuardianLocked"),
		TEXT("Field_Toast_ShrineRested"),
		TEXT("Field_Toast_ReliquaryOpened"),
		TEXT("Field_Toast_PouchFull"),
		TEXT("Field_Toast_EncounterEngage"),
		TEXT("Field_Toast_GuardianLocked"),
		TEXT("Victory_ReturnField"),
		TEXT("Defeat_ReturnShrine"),
		TEXT("Options_RetreatField"),
		TEXT("Elem_Ember"),
		TEXT("Elem_Gale"),
		TEXT("Elem_Stone"),
		TEXT("Elem_Astral"),
		TEXT("Elem_Eclipse"),
		TEXT("Elem_Tag_Ember"),
		TEXT("Elem_Tag_Gale"),
		TEXT("Elem_Tag_Stone"),
		TEXT("Elem_Tag_Astral"),
		TEXT("Elem_Tag_Eclipse"),
		TEXT("Status_Burn"),
		TEXT("Status_Barrier"),
		TEXT("Status_Sunder"),
		TEXT("Status_Haste"),
		TEXT("Status_Tag_Burn"),
		TEXT("Status_Tag_Barrier"),
		TEXT("Status_Tag_Sunder"),
		TEXT("Status_Tag_Haste"),
		TEXT("Camp_Tab_Armory"),
		TEXT("Gear_Slot_Weapon"),
		TEXT("Gear_Slot_Armor"),
		TEXT("Gear_Slot_Relic"),
		TEXT("Camp_ArmoryRow"),
		TEXT("Camp_GearEmpty"),
		TEXT("Camp_GearUnequip"),
		TEXT("Camp_GearInUse"),
		TEXT("Camp_EquippedGear"),
		TEXT("Camp_UnequippedGear"),
		TEXT("Camp_ArmoryPreview"),
		TEXT("Passive_ElemWard"),
		TEXT("Passive_StatusImmune"),
		TEXT("Passive_SpiritSurge"),
		TEXT("Passive_SpellFocus"),
		TEXT("Popup_StatusImmune"),
		TEXT("Victory_GearDrop"),
		TEXT("Boss_PhaseLabel"),
		TEXT("Boss_JudgmentWarning"),
		TEXT("Popup_BossPhaseShift"),
		TEXT("Popup_BossWindup"),
		TEXT("Popup_BossJudgment"),
		TEXT("Victory_CampaignClearTitle"),
		TEXT("Victory_CampaignClearSubtitle"),
		TEXT("Camp_CampaignClearBadge"),
		TEXT("Camp_SlotClearedTag"),
		TEXT("Field_Threat_Pacified")
	};
	return Keys;
}
