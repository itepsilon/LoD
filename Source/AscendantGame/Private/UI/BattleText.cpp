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
		TEXT("Cmd_Ascend"),
		TEXT("Prompt_ChooseCommand"),
		TEXT("Prompt_ChooseTarget"),
		TEXT("Prompt_Strike"),
		TEXT("Result_Perfect"),
		TEXT("Result_Good"),
		TEXT("Result_Miss"),
		TEXT("Result_Counter"),
		TEXT("Result_Hit"),
		TEXT("Result_Heal"),
		TEXT("Label_HP"),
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
		TEXT("Defeat_Title"),
		TEXT("Defeat_Retry"),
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
		TEXT("Options_Close"),
		TEXT("Options_On"),
		TEXT("Options_Off"),
		TEXT("Calib_Title"),
		TEXT("Calib_Instructions"),
		TEXT("Calib_Result"),
		TEXT("Calib_NeedMore"),
		TEXT("Calib_Apply"),
		TEXT("Calib_Retry"),
		TEXT("Hint_Confirm"),
		TEXT("Hint_Back"),
		TEXT("Hint_Strike"),
		TEXT("Hint_Options"),
		TEXT("Hint_Navigate"),
		TEXT("Hint_SkipCinematic")
	};
	return Keys;
}
