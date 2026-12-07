#include "UI/BattlePopupQueue.h"

float FBattlePopupQueue::LifetimeForStyle(EBattlePopupStyle Style)
{
	switch (Style)
	{
	case EBattlePopupStyle::Perfect:
	case EBattlePopupStyle::Good:
	case EBattlePopupStyle::Miss:
	case EBattlePopupStyle::Counter:
	case EBattlePopupStyle::DialHit:
		return 0.8f;
	case EBattlePopupStyle::Mastery:
		return 1.6f;
	case EBattlePopupStyle::Weak:
	case EBattlePopupStyle::Status:
		return 1.15f;
	case EBattlePopupStyle::Damage:
	case EBattlePopupStyle::Heal:
	case EBattlePopupStyle::PowerUp:
	case EBattlePopupStyle::Resist:
		return 1.0f;
	}
	return 1.0f;
}

void FBattlePopupQueue::Add(const FText& Text, const FVector& WorldLocation, EBattlePopupStyle Style)
{
	if (Popups.Num() >= MaxPopups)
	{
		Popups.RemoveAt(0, Popups.Num() - MaxPopups + 1);
	}

	FBattlePopup& Added = Popups.AddDefaulted_GetRef();
	Added.Text = Text;
	Added.WorldLocation = WorldLocation;
	Added.Style = Style;
	Added.Age = 0.0f;
	Added.Lifetime = LifetimeForStyle(Style);
}

void FBattlePopupQueue::Tick(float DeltaSeconds)
{
	if (DeltaSeconds > 0.0f)
	{
		for (FBattlePopup& Popup : Popups)
		{
			Popup.Age += DeltaSeconds;
		}
	}

	Popups.RemoveAll([](const FBattlePopup& Popup)
	{
		return Popup.Age >= Popup.Lifetime;
	});
}

float FBattlePopupQueue::RiseOffset(const FBattlePopup& Popup)
{
	if (Popup.Lifetime <= 0.0f || Popup.Age <= 0.0f)
	{
		return 0.0f;
	}
	const float Progress = FMath::Clamp(Popup.Age / Popup.Lifetime, 0.0f, 1.0f);
	const float Eased = 1.0f - FMath::Square(1.0f - Progress);
	return 60.0f * Eased;
}

float FBattlePopupQueue::Opacity(const FBattlePopup& Popup)
{
	if (Popup.Lifetime <= 0.0f)
	{
		return 0.0f;
	}
	const float Progress = FMath::Clamp(Popup.Age / Popup.Lifetime, 0.0f, 1.0f);
	if (Progress <= 0.7f)
	{
		return 1.0f;
	}
	return FMath::Clamp((1.0f - Progress) / 0.3f, 0.0f, 1.0f);
}
