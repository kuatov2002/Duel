#include "Game/DuelHUD.h"
#include "Game/DuelMenu.h"
#include "Misc/ScopeExit.h"
#include "Combat/CombatComponent.h"
#include "Combat/CombatantData.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"
#include "Game/FeelCapture.h"
#include "GameFramework/Pawn.h"

namespace
{
	// REFERENCE_SPEC, D.
	constexpr float TrailSeconds = 0.3f;
	constexpr float BlinkFrom = 0.85f;
	constexpr float BlinksPerSecond = 5.f;
	const FLinearColor TrackColor(0.f, 0.f, 0.f, 0.45f);
	const FLinearColor PostureColor(1.f, 0.72f, 0.15f);
	const FLinearColor PostureBlinkColor(1.f, 0.38f, 0.05f);
	const FLinearColor TrailColor(1.f, 0.95f, 0.7f);
	const FLinearColor HealthColor(0.75f, 0.1f, 0.08f);
}

void ADuelHUD::DrawPostureBar(const UCombatComponent& Combat, FPostureBar& Bar, float CentreY, float WidthFraction, const TCHAR* Who)
{
	const float Scale = Canvas->SizeY / 1080.f;
	const float HalfWidth = Canvas->SizeX * WidthFraction * 0.5f;
	const float Height = 12.f * Scale;
	const float CentreX = Canvas->SizeX * 0.5f;
	const float Top = Canvas->SizeY * CentreY - Height * 0.5f;
	const float Fraction = FMath::Clamp(Combat.GetPosture() / Combat.GetData().MaxPosture, 0.f, 1.f);

	// The trail chases a rise at a rate that covers any jump in TrailSeconds, and follows a fall at once.
	const float Step = RenderDelta / TrailSeconds;
	Bar.Trail = Fraction > Bar.Trail ? FMath::Min(Fraction, Bar.Trail + FMath::Max(Step * (Fraction - Bar.Trail + 0.1f), 0.002f)) : Fraction;

	const bool bBlink = Fraction >= BlinkFrom && FMath::Fmod(GetWorld()->GetRealTimeSeconds() * BlinksPerSecond, 1.0) < 0.5;
	DrawRect(TrackColor, CentreX - HalfWidth - 2.f, Top - 2.f, HalfWidth * 2.f + 4.f, Height + 4.f);
	if (Fraction > 0.f)
	{
		// The new part first, lighter, the full width of the value; the settled part over it.
		DrawRect(TrailColor, CentreX - HalfWidth * Fraction, Top, HalfWidth * Fraction * 2.f, Height);
		DrawRect(bBlink ? PostureBlinkColor : PostureColor, CentreX - HalfWidth * Bar.Trail, Top, HalfWidth * Bar.Trail * 2.f, Height);
	}
	// The middle mark: where the bar grows from.
	DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.8f), CentreX - 1.f, Top - 3.f * Scale, 2.f, Height + 6.f * Scale);

	if (AFeelCapture* Capture = AFeelCapture::Get(GetWorld()); Capture && Fraction > Bar.Drawn + 0.001f)
	{
		// The proxy "the bar answers within a frame" is measured on what was drawn, not on the model.
		Capture->AddEvent(TEXT("bar"), FString::Printf(TEXT("%s drawn=%.3f blink=%d"), Who, Fraction, static_cast<int32>(Fraction >= BlinkFrom)), true);
	}
	Bar.Drawn = Fraction;
}

void ADuelHUD::DrawHealthBar(const UCombatComponent& Combat, float CentreY, float WidthFraction, int32 Pips)
{
	const float Scale = Canvas->SizeY / 1080.f;
	const float Width = Canvas->SizeX * WidthFraction;
	const float Height = 6.f * Scale;
	const float Left = (Canvas->SizeX - Width) * 0.5f;
	const float Top = Canvas->SizeY * CentreY - Height * 0.5f;
	const float Fraction = FMath::Clamp(Combat.GetHealth() / Combat.GetData().MaxHealth, 0.f, 1.f);
	DrawRect(TrackColor, Left - 2.f, Top - 2.f, Width + 4.f, Height + 4.f);
	DrawRect(HealthColor, Left, Top, Width * Fraction, Height);
	// Lives of the boss, heal charges of the player: plain squares next to the bar.
	for (int32 Index = 0; Index < Pips; ++Index)
	{
		DrawRect(HealthColor, Left + Width + (10.f + Index * 14.f) * Scale, Top - 2.f * Scale, 10.f * Scale, 10.f * Scale);
	}
}

void ADuelHUD::DrawHUD()
{
	Super::DrawHUD();

	const APawn* Pawn = GetOwningPawn();
	const UCombatComponent* Player = Pawn ? Pawn->FindComponentByClass<UCombatComponent>() : nullptr;
	if (!Player || !Canvas)
	{
		return;
	}
	ON_SCOPE_EXIT
	{
		// The pause menu over everything, when it is open.
		FDuelMenu::Get().Draw(Canvas, PlayerOwner);
	};
	DrawPostureBar(*Player, PlayerBar, 0.9f, 0.3f, TEXT("player"));
	DrawHealthBar(*Player, 0.93f, 0.3f, Player->GetHealChargesLeft());

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		const UCombatComponent* Boss = *It != Pawn ? It->FindComponentByClass<UCombatComponent>() : nullptr;
		if (Boss && !Boss->IsDead())
		{
			DrawHealthBar(*Boss, 0.05f, 0.44f, Boss->GetLivesLeft());
			DrawPostureBar(*Boss, BossBar, 0.08f, 0.44f, TEXT("boss"));
			break;
		}
	}
}
