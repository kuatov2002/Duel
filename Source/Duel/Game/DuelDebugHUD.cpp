#include "Game/DuelDebugHUD.h"
#include "Game/FeelCapture.h"
#include "Combat/ActionData.h"
#include "Combat/CombatComponent.h"
#include "Combat/CombatDebug.h"
#include "Combat/CombatantData.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"

namespace
{
	const TCHAR* OutcomeName(EHitOutcome Outcome)
	{
		switch (Outcome)
		{
		case EHitOutcome::PerfectDeflect: return TEXT("Perfect");
		case EHitOutcome::LateDeflect: return TEXT("Late");
		case EHitOutcome::Guard: return TEXT("Guard");
		case EHitOutcome::Hit: return TEXT("Hit");
		default: return TEXT("Avoided");
		}
	}

	FLinearColor OutcomeColor(EHitOutcome Outcome)
	{
		switch (Outcome)
		{
		case EHitOutcome::PerfectDeflect: return FLinearColor(1.f, 0.85f, 0.2f);
		case EHitOutcome::LateDeflect: return FLinearColor(0.9f, 0.5f, 0.1f);
		case EHitOutcome::Guard: return FLinearColor(0.5f, 0.7f, 1.f);
		case EHitOutcome::Hit: return FLinearColor(1.f, 0.2f, 0.2f);
		default: return FLinearColor::Gray;
		}
	}
}

void ADuelDebugHUD::DrawHUD()
{
	Super::DrawHUD();

	if (const AFeelCapture* Capture = AFeelCapture::Get(GetWorld()); Capture && Canvas)
	{
		// Every captured frame carries its own number and state, so a sheet of frames reads without the log.
		DrawText(Capture->DescribeFrame(), FLinearColor::Yellow, 40.f, Canvas->SizeY - 70.f, GEngine->GetLargeFont(), 2.2f);
	}

	const APawn* Pawn = GetOwningPawn();
	const UCombatComponent* Player = Pawn ? Pawn->FindComponentByClass<UCombatComponent>() : nullptr;
	if (!DuelDebug::ShowWindows() || !Player || !Canvas)
	{
		return;
	}

	const UFont* Font = GEngine->GetMediumFont();
	const float LineHeight = 22.f;
	float X = 40.f;
	float Y = 40.f;
	auto Line = [&](const FString& Text, const FLinearColor& Color = FLinearColor::White)
	{
		DrawText(Text, Color, X, Y, const_cast<UFont*>(Font), 1.2f);
		Y += LineHeight;
	};

	const UCombatantData& D = Player->GetData();
	Line(FString::Printf(TEXT("Player  HP %3.0f  Posture %3.0f  Heals %d%s%s"), Player->GetHealth(), Player->GetPosture(), Player->GetHealChargesLeft(),
		Player->IsGuardHeld() ? TEXT("  [guard]") : TEXT(""), Player->IsPostureBroken() ? TEXT("  [broken]") : TEXT("")));

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		const UCombatComponent* Other = *It != Pawn ? It->FindComponentByClass<UCombatComponent>() : nullptr;
		if (Other)
		{
			Line(FString::Printf(TEXT("%s  HP %3.0f  Posture %3.0f%s"), *It->GetActorNameOrLabel(), Other->GetHealth(), Other->GetPosture(),
				Other->IsPostureBroken() ? TEXT("  [broken]") : TEXT("")));
		}
	}

	const float NextPerfectMs = Player->GetNextPerfectWindow() * 1000.f;
	Line(FString::Printf(TEXT("Perfect window %3.0f ms  (spam %d)"), NextPerfectMs, Player->GetSpamCount()),
		Player->GetSpamCount() > 0 ? FLinearColor(1.f, 0.5f, 0.1f) : FLinearColor::White);

	const UActionData* Action = Player->GetCurrentAction();
	Line(FString::Printf(TEXT("Action %s  buffered %d  %s"), Action ? *Action->GetName() : TEXT("none"), Player->GetNumBufferedInputs(),
		*Player->StateTags.ToStringSimple()));

	// Timeline. X axis: press time relative to contact, contact at 0. A press inside the
	// coloured bands would have been a deflect.
	Y += 8.f;
	const float MsRange = 400.f;         // shows -400 ms .. +100 ms
	const float MsAfter = 100.f;
	const float Width = 500.f;
	const float PixelsPerMs = Width / (MsRange + MsAfter);
	const float ZeroX = X + MsRange * PixelsPerMs;
	const float RowHeight = 16.f;
	const TArray<FHitResolution>& Exchanges = Player->GetRecentExchanges();
	const float Height = RowHeight * FMath::Max(1, Exchanges.Num());

	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), X, Y, Width, Height);
	const float LateWidth = D.LateWindowEnd * 1000.f * PixelsPerMs;
	const float PerfectWidth = D.PerfectWindow * 1000.f * PixelsPerMs;
	DrawRect(FLinearColor(0.9f, 0.5f, 0.1f, 0.25f), ZeroX - LateWidth, Y, LateWidth, Height);
	DrawRect(FLinearColor(1.f, 0.85f, 0.2f, 0.35f), ZeroX - PerfectWidth, Y, PerfectWidth, Height);
	DrawLine(ZeroX, Y, ZeroX, Y + Height, FLinearColor::White, 2.f);

	for (int32 Index = 0; Index < Exchanges.Num(); ++Index)
	{
		// Newest on top.
		const FHitResolution& Exchange = Exchanges[Exchanges.Num() - 1 - Index];
		const float RowY = Y + Index * RowHeight;
		const FLinearColor Color = OutcomeColor(Exchange.Outcome);
		FString Label = OutcomeName(Exchange.Outcome);
		if (Exchange.bHadPress)
		{
			const float MarkerX = ZeroX + FMath::Clamp(Exchange.PressOffsetMs, -MsRange, MsAfter) * PixelsPerMs;
			DrawRect(Color, MarkerX - 2.f, RowY + 2.f, 4.f, RowHeight - 4.f);
			Label = FString::Printf(TEXT("%+.0f ms  %s"), Exchange.PressOffsetMs, OutcomeName(Exchange.Outcome));
		}
		DrawText(Label, Color, X + Width + 12.f, RowY - 2.f, const_cast<UFont*>(Font), 1.f);
	}
}
