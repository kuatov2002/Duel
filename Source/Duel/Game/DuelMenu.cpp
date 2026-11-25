#include "Game/DuelMenu.h"
#include "AudioDevice.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "EnhancedActionKeyMapping.h"
#include "Game/DuelGameMode.h"
#include "Game/DuelInputConfig.h"
#include "Game/DuelSettings.h"
#include "HAL/IConsoleManager.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* Section = TEXT("Duel.Settings");

	bool IsUp(const FKey& K) { return K == EKeys::Up || K == EKeys::W || K == EKeys::Gamepad_DPad_Up || K == EKeys::Gamepad_LeftStick_Up; }
	bool IsDown(const FKey& K) { return K == EKeys::Down || K == EKeys::S || K == EKeys::Gamepad_DPad_Down || K == EKeys::Gamepad_LeftStick_Down; }
	bool IsLeft(const FKey& K) { return K == EKeys::Left || K == EKeys::A || K == EKeys::Gamepad_DPad_Left || K == EKeys::Gamepad_LeftStick_Left; }
	bool IsRight(const FKey& K) { return K == EKeys::Right || K == EKeys::D || K == EKeys::Gamepad_DPad_Right || K == EKeys::Gamepad_LeftStick_Right; }
	bool IsAccept(const FKey& K) { return K == EKeys::Enter || K == EKeys::SpaceBar || K == EKeys::Gamepad_FaceButton_Bottom; }
	bool IsBack(const FKey& K) { return K == EKeys::BackSpace || K == EKeys::Gamepad_FaceButton_Right; }
	bool IsPause(const FKey& K) { return K == EKeys::Escape || K == EKeys::Gamepad_Special_Right; }

	FString Percent(float V) { return FString::Printf(TEXT("%d%%"), FMath::RoundToInt(V * 100.f)); }

	/** The bound keys of one action, as the engine names them. */
	FString KeysOf(const UInputMappingContext* Context, const UInputAction* Action)
	{
		TArray<FString> Names;
		for (const FEnhancedActionKeyMapping& Mapping : Context ? Context->GetMappings() : TArray<FEnhancedActionKeyMapping>())
		{
			if (Mapping.Action == Action)
			{
				Names.AddUnique(Mapping.Key.GetDisplayName(false).ToString());
			}
		}
		return FString::Join(Names, TEXT(", "));
	}
}

FDuelMenu& FDuelMenu::Get()
{
	static FDuelMenu Menu;
	static bool bLoaded = false;
	if (!bLoaded)
	{
		bLoaded = true;
		Menu.Load();
	}
	return Menu;
}

void FDuelMenu::Load()
{
	GConfig->GetFloat(Section, TEXT("Volume"), Volume, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("LookSensitivity"), LookSensitivity, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("InvertY"), bInvertY, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("ShakeScale"), ShakeScale, GGameUserSettingsIni);
}

void FDuelMenu::Save() const
{
	GConfig->SetFloat(Section, TEXT("Volume"), Volume, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("LookSensitivity"), LookSensitivity, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("InvertY"), bInvertY, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("ShakeScale"), ShakeScale, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void FDuelMenu::Apply() const
{
	if (GEngine)
	{
		if (FAudioDeviceHandle Device = GEngine->GetMainAudioDevice())
		{
			Device->SetTransientPrimaryVolume(Volume);
		}
	}
	if (IConsoleVariable* Shake = IConsoleManager::Get().FindConsoleVariable(TEXT("combat.ShakeScale")))
	{
		Shake->Set(ShakeScale, ECVF_SetByGameSetting);
	}
}

int32 FDuelMenu::NumItems() const
{
	switch (Page)
	{
	case EPage::Main: return 4;     // continue, settings, restart, quit
	case EPage::Settings: return 6; // volume, look, invert, shake, controls, back
	case EPage::Controls: return 1; // back
	default: return 0;
	}
}

void FDuelMenu::Open(APlayerController* Controller, EPage NewPage)
{
	Page = NewPage;
	Selected = 0;
	if (Controller)
	{
		Controller->SetPause(true);
	}
}

void FDuelMenu::Close(APlayerController* Controller)
{
	Page = EPage::Closed;
	Save();
	Apply();
	if (Controller)
	{
		Controller->SetPause(false);
	}
}

void FDuelMenu::Adjust(int32 Direction)
{
	if (Page != EPage::Settings)
	{
		return;
	}
	switch (Selected)
	{
	case 0: Volume = FMath::Clamp(Volume + 0.1f * Direction, 0.f, 1.f); break;
	case 1: LookSensitivity = FMath::Clamp(LookSensitivity + 0.1f * Direction, 0.2f, 3.f); break;
	case 2: bInvertY = !bInvertY; break;
	case 3: ShakeScale = FMath::Clamp(ShakeScale + 0.25f * Direction, 0.f, 1.f); break;
	default: break;
	}
	Apply();
}

void FDuelMenu::Activate(APlayerController* Controller)
{
	if (Page == EPage::Main)
	{
		switch (Selected)
		{
		case 0: Close(Controller); break;
		case 1: Page = EPage::Settings; Selected = 0; break;
		case 2:
			Close(Controller);
			if (ADuelGameMode* Mode = Controller ? Controller->GetWorld()->GetAuthGameMode<ADuelGameMode>() : nullptr)
			{
				Mode->RestartFight();
			}
			break;
		case 3: UKismetSystemLibrary::QuitGame(Controller, Controller, EQuitPreference::Quit, false); break;
		default: break;
		}
	}
	else if (Page == EPage::Settings)
	{
		if (Selected == 4) { Page = EPage::Controls; Selected = 0; }
		else if (Selected == 5) { Page = EPage::Main; Selected = 1; Save(); }
		else { Adjust(1); }
	}
	else if (Page == EPage::Controls)
	{
		Page = EPage::Settings;
		Selected = 4;
	}
}

bool FDuelMenu::HandleKey(APlayerController* Controller, const FKey& Key)
{
	if (IsPause(Key))
	{
		if (IsOpen()) { Close(Controller); } else { Open(Controller, EPage::Main); }
		return true;
	}
	if (!IsOpen())
	{
		return false;
	}
	const int32 Count = NumItems();
	if (IsUp(Key)) { Selected = (Selected + Count - 1) % Count; }
	else if (IsDown(Key)) { Selected = (Selected + 1) % Count; }
	else if (IsLeft(Key)) { Adjust(-1); }
	else if (IsRight(Key)) { Adjust(1); }
	else if (IsAccept(Key)) { Activate(Controller); }
	else if (IsBack(Key))
	{
		if (Page == EPage::Main) { Close(Controller); }
		else { Page = Page == EPage::Controls ? EPage::Settings : EPage::Main; Selected = 0; Save(); }
	}
	// While open the menu owns every key: nothing reaches the fight.
	return true;
}

void FDuelMenu::Draw(UCanvas* Canvas, APlayerController* Controller) const
{
	if (!IsOpen() || !Canvas || !GEngine)
	{
		return;
	}
	const float Scale = Canvas->SizeY / 1080.f;
	FCanvasTileItem Shade(FVector2D::ZeroVector, FVector2D(Canvas->SizeX, Canvas->SizeY), FLinearColor(0.f, 0.f, 0.f, 0.6f));
	Shade.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Shade);

	TArray<FString> Lines;
	switch (Page)
	{
	case EPage::Main:
		Lines = { TEXT("Продолжить"), TEXT("Настройки"), TEXT("Начать бой заново"), TEXT("Выйти") };
		break;
	case EPage::Settings:
		Lines = {
			FString::Printf(TEXT("Громкость   < %s >"), *Percent(Volume)),
			FString::Printf(TEXT("Чувствительность камеры   < %.1f >"), LookSensitivity),
			FString::Printf(TEXT("Инверсия по вертикали   < %s >"), bInvertY ? TEXT("да") : TEXT("нет")),
			FString::Printf(TEXT("Тряска камеры   < %s >"), *Percent(ShakeScale)),
			TEXT("Управление"),
			TEXT("Назад") };
		break;
	case EPage::Controls:
	{
		const UDuelInputConfig* Input = UDuelSettings::Get().InputConfig.LoadSynchronous();
		const UInputMappingContext* Context = Input ? Input->MappingContext.Get() : nullptr;
		Lines.Add(TEXT("Назад"));
		if (Input)
		{
			const TPair<const TCHAR*, const UInputAction*> Rows[] = {
				{ TEXT("Движение"), Input->MoveAction }, { TEXT("Атака"), Input->AttackAction },
				{ TEXT("Блок: нажатие - отражение, удержание - блок"), Input->GuardAction },
				{ TEXT("Уклонение; в опасный выпад - контратака"), Input->DodgeAction }, { TEXT("Прыжок"), Input->JumpAction },
				{ TEXT("Лечение"), Input->HealAction }, { TEXT("Захват цели"), Input->LockOnAction } };
			for (const auto& Row : Rows)
			{
				Lines.Add(FString::Printf(TEXT("%s:  %s"), Row.Key, *KeysOf(Context, Row.Value)));
			}
			Lines.Add(TEXT("Пауза:  Escape, Gamepad Special Right"));
		}
		break;
	}
	default:
		break;
	}

	UFont* Font = GEngine->GetLargeFont();
	const float LineHeight = 46.f * Scale;
	float Y = Canvas->SizeY * 0.5f - Lines.Num() * LineHeight * 0.5f;
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		const bool bSelectable = Page != EPage::Controls || Index == 0;
		const bool bSelected = bSelectable && Index == Selected;
		float W = 0.f, H = 0.f;
		Canvas->TextSize(Font, Lines[Index], W, H, Scale * 1.3f, Scale * 1.3f);
		FCanvasTextItem Text(FVector2D(Canvas->SizeX * 0.5f - W * 0.5f, Y), FText::FromString(Lines[Index]), Font,
			bSelected ? FLinearColor(1.f, 0.72f, 0.15f) : (bSelectable ? FLinearColor::White : FLinearColor(0.8f, 0.8f, 0.8f)));
		Text.Scale = FVector2D(Scale * 1.3f);
		Canvas->DrawItem(Text);
		Y += LineHeight;
	}
}

void ADuelPlayerController::BeginPlay()
{
	Super::BeginPlay();
	FDuelMenu::Get().Apply();
}

bool ADuelPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	if (Params.Event == IE_Pressed && FDuelMenu::Get().HandleKey(this, Params.Key))
	{
		return true;
	}
	if (FDuelMenu::Get().IsOpen())
	{
		return true;
	}
	return Super::InputKey(Params);
}
