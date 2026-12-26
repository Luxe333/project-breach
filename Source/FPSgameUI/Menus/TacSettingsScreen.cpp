#include "Menus/TacSettingsScreen.h"

#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Core/TacContent.h"
#include "Data/TacInputConfig.h"
#include "Hud/TacReticle.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Settings/TacUserSettings.h"
#include "Widgets/TacControls.h"
#include "Widgets/TacPainter.h"

#define LOCTEXT_NAMESPACE "TacSettings"

namespace
{
	constexpr float LabelWidth = 300.f;

	/** Mouse resolution used to translate the sensitivity into a distance on the desk. */
	constexpr float ReferenceDpi = 800.f;

	struct FCrosshairColor
	{
		FText Name;
		FLinearColor Color;
	};

	const TArray<FCrosshairColor>& GetCrosshairColors()
	{
		static const TArray<FCrosshairColor> Colors = {
			{ LOCTEXT("Tide", "Tide"), FLinearColor(0.25f, 1.f, 0.85f) }, { LOCTEXT("White", "White"), FLinearColor::White },
			{ LOCTEXT("Green", "Green"), FLinearColor(0.1f, 1.f, 0.1f) }, { LOCTEXT("Yellow", "Yellow"), FLinearColor(1.f, 0.9f, 0.05f) },
			{ LOCTEXT("Magenta", "Magenta"), FLinearColor(1.f, 0.1f, 0.9f) }, { LOCTEXT("Red", "Red"), FLinearColor(1.f, 0.05f, 0.03f) } };
		return Colors;
	}

	FText DescribeSensitivity(float Sensitivity)
	{
		const float Counts = 360.f / FMath::Max(Sensitivity * UTacUserSettings::DegreesPerCount, UE_SMALL_NUMBER);
		return FText::Format(LOCTEXT("FullTurn", "A full turn takes {0} cm at {1} dpi"), FMath::RoundToInt(Counts / ReferenceDpi * 2.54f), FMath::RoundToInt(ReferenceDpi));
	}

	FKey GetBoundKey(const FTacKeyBinding& Binding)
	{
		const FKey* Override = UTacUserSettings::Get().KeyOverrides.Find(Binding.BindingName);
		return Override ? *Override : Binding.DefaultKey;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Crosshair preview
// ---------------------------------------------------------------------------------------------------------------------

UWidget* UTacCrosshairPreview::Build()
{
	SetVisibility(ESlateVisibility::HitTestInvisible);
	return MakeSized(MakeSpace(1.f, 1.f), 620.f, 150.f);
}

int32 UTacCrosshairPreview::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	FTacPainter Painter(AllottedGeometry, OutDrawElements, LayerId, InWidgetStyle);
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	const FLinearColor Backdrops[] = { FLinearColor(0.02f, 0.03f, 0.035f), FLinearColor(0.2f, 0.19f, 0.17f), FLinearColor(0.62f, 0.64f, 0.62f) };
	const float Width = Size.X / UE_ARRAY_COUNT(Backdrops);
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Backdrops); ++Index)
	{
		Painter.Box(FVector2f(Width * Index, 0.f), FVector2f(Width, Size.Y), Backdrops[Index]);
	}
	Painter.Raise();
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Backdrops); ++Index)
	{
		UTacReticle::PaintCrosshair(Painter, FVector2f(Width * (Index + 0.5f), Size.Y * 0.5f), UTacUserSettings::Get().Crosshair, 0.f);
	}
	return Painter.GetLayer();
}

// ---------------------------------------------------------------------------------------------------------------------
// Frame
// ---------------------------------------------------------------------------------------------------------------------

UWidget* UTacSettingsScreen::Build()
{
	const FText Names[] = { LOCTEXT("Video", "DISPLAY"), LOCTEXT("Graphics", "GRAPHICS"), LOCTEXT("Audio", "AUDIO"), LOCTEXT("Mouse", "MOUSE"), LOCTEXT("Keys", "KEY BINDINGS"), LOCTEXT("Crosshair", "CROSSHAIR") };
	UVerticalBox* Sidebar = Make<UVerticalBox>();
	Add(Sidebar, MakeText(LOCTEXT("Title", "SETTINGS"), ETacFont::Display, 28.f), FMargin(0.f, 0.f, 0.f, 18.f));
	for (int32 Index = 0; Index < static_cast<int32>(EPage::Count); ++Index)
	{
		UTacButton* Button = Make<UTacButton>();
		Button->SetLabel(Names[Index]);
		Button->SetFontSize(15.f);
		Button->OnPressed = [this, Index]() { ShowPage(static_cast<EPage>(Index)); };
		PageButtons.Add(Button);
		Add(Sidebar, Button, FMargin(0.f, 0.f, 0.f, 4.f));
	}
	Add(Sidebar, MakeSpace(1.f, 1.f), FMargin(), HAlign_Fill, 1.f);

	ApplyButton = Make<UTacButton>();
	ApplyButton->SetLabel(LOCTEXT("Apply", "APPLY RESOLUTION"));
	ApplyButton->SetFontSize(14.f);
	ApplyButton->SetPrimary(true);
	ApplyButton->OnPressed = [this]()
	{
		UTacUserSettings::Get().ApplyResolutionSettings(false);
		UTacUserSettings::Get().ConfirmVideoMode();
		SetShown(*ApplyButton, false);
	};
	Add(Sidebar, ApplyButton, FMargin(0.f, 0.f, 0.f, 4.f));
	UTacButton* Defaults = Make<UTacButton>();
	Defaults->SetLabel(LOCTEXT("Defaults", "RESTORE DEFAULTS"));
	Defaults->SetFontSize(13.f);
	Defaults->OnPressed = [this]() { RestoreDefaults(); };
	Add(Sidebar, Defaults, FMargin(0.f, 0.f, 0.f, 4.f));
	UTacButton* Close = Make<UTacButton>();
	Close->SetLabel(LOCTEXT("Close", "BACK"));
	Close->SetFontSize(15.f);
	Close->OnPressed = [this]()
	{
		Commit();
		if (OnClosed)
		{
			OnClosed();
		}
	};
	Add(Sidebar, Close);

	Rows = Make<UScrollBox>();
	Rows->SetScrollbarThickness(FVector2D(5.0, 5.0));

	UHorizontalBox* Columns = Make<UHorizontalBox>();
	Add(Columns, MakeSized(Sidebar, 230.f, 0.f), FMargin(), VAlign_Fill);
	Add(Columns, MakeRule(1.f, 1.f), FMargin(26.f, 0.f), VAlign_Fill);
	Add(Columns, Rows, FMargin(), VAlign_Fill, 1.f);
	return MakeSized(MakePlate(Columns, TacStyle::PlateSolid, FMargin(30.f, 26.f)), 1180.f, 780.f);
}

void UTacSettingsScreen::Open()
{
	ShowPage(Current);
}

void UTacSettingsScreen::ShowPage(EPage Page)
{
	Current = Page;
	for (int32 Index = 0; Index < PageButtons.Num(); ++Index)
	{
		PageButtons[Index]->SetSelected(Index == static_cast<int32>(Page));
	}
	Rows->ClearChildren();
	UTacUserSettings& Settings = UTacUserSettings::Get();
	SetShown(*ApplyButton, Settings.IsScreenResolutionDirty() || Settings.IsFullscreenModeDirty());
	switch (Page)
	{
	case EPage::Graphics:	BuildGraphics(Settings); break;
	case EPage::Audio:		BuildAudio(Settings); break;
	case EPage::Mouse:		BuildMouse(Settings); break;
	case EPage::Keys:		BuildKeys(Settings); break;
	case EPage::Crosshair:	BuildCrosshair(Settings); break;
	default:				BuildVideo(Settings); break;
	}
}

void UTacSettingsScreen::Commit()
{
	UTacUserSettings& Settings = UTacUserSettings::Get();
	if (Settings.IsScreenResolutionDirty() || Settings.IsFullscreenModeDirty())
	{
		Settings.RevertVideoMode();		// Chosen but never applied.
	}
	Settings.ValidateSettings();
	Settings.ApplyNonResolutionSettings();
	ApplyLive();
	Settings.SaveSettings();
}

void UTacSettingsScreen::ApplyLive()
{
	UTacUserSettings::Get().ApplyRuntimeSettings(GetWorld());
}

void UTacSettingsScreen::RestoreDefaults()
{
	UTacUserSettings& Settings = UTacUserSettings::Get();
	const FIntPoint Resolution = Settings.GetScreenResolution();
	const EWindowMode::Type Mode = Settings.GetFullscreenMode();
	const FString PlayerName = Settings.PlayerName;
	Settings.SetToDefaults();
	// Neither the window nor the player's identity should change behind their back.
	Settings.SetScreenResolution(Resolution);
	Settings.SetFullscreenMode(Mode);
	Settings.PlayerName = PlayerName;
	Settings.ApplyNonResolutionSettings();
	ApplyLive();
	ShowPage(Current);
}

// ---------------------------------------------------------------------------------------------------------------------
// Rows
// ---------------------------------------------------------------------------------------------------------------------

void UTacSettingsScreen::AddHeading(const FText& Text)
{
	UScrollBoxSlot* NewSlot = Cast<UScrollBoxSlot>(Rows->AddChild(MakeText(Text, ETacFont::Label, 9.f, TacStyle::TextDim)));
	NewSlot->SetPadding(FMargin(0.f, Rows->GetChildrenCount() > 1 ? 18.f : 0.f, 0.f, 8.f));
}

void UTacSettingsScreen::AddRow(const FText& Label, UWidget* Control, const FText& Hint)
{
	UVerticalBox* Lines = Make<UVerticalBox>();
	Add(Lines, MakeText(Label, ETacFont::Strong, 13.f));
	if (!Hint.IsEmpty())
	{
		Add(Lines, MakeParagraph(Hint, 10.5f, 400.f));
	}
	UHorizontalBox* Row = Make<UHorizontalBox>();
	Add(Row, MakeSized(Lines, LabelWidth, 0.f), FMargin(), VAlign_Center, 1.f);
	Add(Row, Control, FMargin(20.f, 0.f, 10.f, 0.f));
	UScrollBoxSlot* NewSlot = Cast<UScrollBoxSlot>(Rows->AddChild(MakeSized(Row, 0.f, Hint.IsEmpty() ? 44.f : 52.f)));
	NewSlot->SetHorizontalAlignment(HAlign_Fill);
}

void UTacSettingsScreen::AddSlider(const FText& Label, float Min, float Max, float Step, float Value, int32 Digits, TFunction<void(float)> Changed, const FText& Hint)
{
	FNumberFormattingOptions Format;
	Format.SetMinimumFractionalDigits(Digits).SetMaximumFractionalDigits(Digits);
	UTextBlock* Number = MakeText(FText::AsNumber(Value, &Format), ETacFont::Display, 15.f, TacStyle::Text, ETextJustify::Right);
	UTacSlider* Slider = Make<UTacSlider>();
	Slider->Setup(Min, Max, Step);
	Slider->SetValue(Value);
	Slider->OnChanged = [Number, Format, Changed = MoveTemp(Changed)](float NewValue)
	{
		Number->SetText(FText::AsNumber(NewValue, &Format));
		Changed(NewValue);
	};
	UHorizontalBox* Control = Make<UHorizontalBox>();
	Add(Control, Slider);
	Add(Control, MakeSized(Number, 62.f, 0.f));
	AddRow(Label, Control, Hint);
}

void UTacSettingsScreen::AddChoice(const FText& Label, const TArray<FText>& Options, int32 Index, TFunction<void(int32)> Changed, const FText& Hint)
{
	UTacChoice* Choice = Make<UTacChoice>();
	Choice->SetOptions(Options, Index);
	Choice->OnChanged = MoveTemp(Changed);
	AddRow(Label, Choice, Hint);
}

void UTacSettingsScreen::AddToggle(const FText& Label, bool bValue, TFunction<void(bool)> Changed, const FText& Hint)
{
	AddChoice(Label, { LOCTEXT("Off", "Off"), LOCTEXT("On", "On") }, bValue ? 1 : 0, [Changed = MoveTemp(Changed)](int32 Index) { Changed(Index == 1); }, Hint);
}

// ---------------------------------------------------------------------------------------------------------------------
// Pages
// ---------------------------------------------------------------------------------------------------------------------

void UTacSettingsScreen::BuildVideo(UTacUserSettings& Settings)
{
	AddHeading(LOCTEXT("Screen", "SCREEN"));
	const EWindowMode::Type Modes[] = { EWindowMode::Fullscreen, EWindowMode::WindowedFullscreen, EWindowMode::Windowed };
	int32 ModeIndex = 0;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Modes); ++Index)
	{
		ModeIndex = Settings.GetFullscreenMode() == Modes[Index] ? Index : ModeIndex;
	}
	const auto MarkDirty = [this, &Settings]() { SetShown(*ApplyButton, Settings.IsScreenResolutionDirty() || Settings.IsFullscreenModeDirty()); };
	AddChoice(LOCTEXT("Mode", "Window mode"), { LOCTEXT("Fullscreen", "Fullscreen"), LOCTEXT("Borderless", "Borderless"), LOCTEXT("Windowed", "Windowed") }, ModeIndex,
		[&Settings, MarkDirty](int32 Index)
		{
			const EWindowMode::Type Choices[] = { EWindowMode::Fullscreen, EWindowMode::WindowedFullscreen, EWindowMode::Windowed };
			Settings.SetFullscreenMode(Choices[Index]);
			MarkDirty();
		}, LOCTEXT("ModeHint", "Fullscreen has the lowest input latency"));

	TArray<FIntPoint> Resolutions;
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
	Resolutions.AddUnique(Settings.GetScreenResolution());
	Resolutions.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X * A.Y < B.X * B.Y; });
	TArray<FText> ResolutionNames;
	for (const FIntPoint& Resolution : Resolutions)
	{
		ResolutionNames.Add(FText::FromString(FString::Printf(TEXT("%d x %d"), Resolution.X, Resolution.Y)));
	}
	AddChoice(LOCTEXT("Resolution", "Resolution"), ResolutionNames, Resolutions.IndexOfByKey(Settings.GetScreenResolution()),
		[&Settings, Resolutions, MarkDirty](int32 Index) { Settings.SetScreenResolution(Resolutions[Index]); MarkDirty(); });
	float ScaleNormalized = 0.f;
	float Scale = 0.f;
	float MinScale = 0.f;
	float MaxScale = 0.f;
	Settings.GetResolutionScaleInformationEx(ScaleNormalized, Scale, MinScale, MaxScale);
	// Zero is the engine's way of saying that nobody has chosen a value.
	AddSlider(LOCTEXT("Scale", "Render scale"), 50.f, 100.f, 5.f, Scale > 0.f ? Scale : 100.f, 0,
		[&Settings](float Value) { Settings.SetResolutionScaleValueEx(Value); Settings.ApplyNonResolutionSettings(); }, LOCTEXT("ScaleHint", "Lower values raise the frame rate and soften the picture"));

	AddHeading(LOCTEXT("Timing", "TIMING"));
	AddToggle(LOCTEXT("VSync", "Vertical sync"), Settings.IsVSyncEnabled(), [&Settings](bool bOn) { Settings.SetVSyncEnabled(bOn); Settings.ApplyNonResolutionSettings(); },
		LOCTEXT("VSyncHint", "Adds latency. Leave it off for competitive play"));
	const TArray<float> Limits = { 0.f, 60.f, 120.f, 144.f, 165.f, 240.f, 360.f };
	TArray<FText> LimitNames;
	for (const float Limit : Limits)
	{
		LimitNames.Add(Limit > 0.f ? FText::Format(LOCTEXT("Fps", "{0} fps"), FMath::RoundToInt(Limit)) : LOCTEXT("Unlimited", "Unlimited"));
	}
	AddChoice(LOCTEXT("Limit", "Frame rate limit"), LimitNames, FMath::Max(0, Limits.IndexOfByPredicate([&Settings](float Limit) { return FMath::IsNearlyEqual(Limit, Settings.GetFrameRateLimit(), 1.f); })),
		[&Settings, Limits](int32 Index) { Settings.SetFrameRateLimit(Limits[Index]); Settings.ApplyNonResolutionSettings(); });

	AddHeading(LOCTEXT("View", "VIEW"));
	AddSlider(LOCTEXT("Fov", "Field of view"), 80.f, 110.f, 1.f, Settings.FieldOfView, 0, [&Settings](float Value) { Settings.FieldOfView = Value; }, LOCTEXT("FovHint", "Horizontal, in degrees"));
	AddToggle(LOCTEXT("Performance", "Performance display"), Settings.bShowPerformance, [&Settings](bool bOn) { Settings.bShowPerformance = bOn; }, LOCTEXT("PerformanceHint", "Frame rate, frame time and ping"));
}

void UTacSettingsScreen::BuildGraphics(UTacUserSettings& Settings)
{
	const TArray<FText> Levels = { LOCTEXT("Low", "Low"), LOCTEXT("Medium", "Medium"), LOCTEXT("High", "High"), LOCTEXT("Epic", "Epic") };
	AddHeading(LOCTEXT("Quality", "QUALITY"));

	// The last entry stands for "different levels below" and cannot be picked, only shown.
	TArray<FText> Presets = Levels;
	const int32 Overall = Settings.GetSharedQualityLevel();
	if (Overall < 0)
	{
		Presets.Add(LOCTEXT("Custom", "Custom"));
	}
	AddChoice(LOCTEXT("Preset", "Preset"), Presets, Overall < 0 ? Presets.Num() - 1 : FMath::Min(Overall, Levels.Num() - 1), [this, &Settings](int32 Index)
	{
		Settings.SetOverallScalabilityLevel(FMath::Min(Index, 3));
		Settings.ApplyNonResolutionSettings();
		ShowPage(EPage::Graphics);
	}, LOCTEXT("PresetHint", "Smoke blocks sight equally on every level"));

	struct FOption
	{
		FText Label;
		int32 (UGameUserSettings::*Get)() const;
		void (UGameUserSettings::*Set)(int32);
	};
	const FOption Options[] = {
		{ LOCTEXT("Antialiasing", "Anti-aliasing"), &UGameUserSettings::GetAntiAliasingQuality, &UGameUserSettings::SetAntiAliasingQuality },
		{ LOCTEXT("Shadows", "Shadows"), &UGameUserSettings::GetShadowQuality, &UGameUserSettings::SetShadowQuality },
		{ LOCTEXT("Textures", "Textures"), &UGameUserSettings::GetTextureQuality, &UGameUserSettings::SetTextureQuality },
		{ LOCTEXT("Effects", "Effects"), &UGameUserSettings::GetVisualEffectQuality, &UGameUserSettings::SetVisualEffectQuality },
		{ LOCTEXT("PostProcess", "Post-processing"), &UGameUserSettings::GetPostProcessingQuality, &UGameUserSettings::SetPostProcessingQuality },
		{ LOCTEXT("Distance", "View distance"), &UGameUserSettings::GetViewDistanceQuality, &UGameUserSettings::SetViewDistanceQuality },
		{ LOCTEXT("Shading", "Shading"), &UGameUserSettings::GetShadingQuality, &UGameUserSettings::SetShadingQuality } };
	AddHeading(LOCTEXT("Details", "DETAILS"));
	for (const FOption& Option : Options)
	{
		AddChoice(Option.Label, Levels, FMath::Clamp((Settings.*Option.Get)(), 0, Levels.Num() - 1), [&Settings, Set = Option.Set](int32 Index)
		{
			(Settings.*Set)(Index);
			Settings.ApplyNonResolutionSettings();
		});
	}
}

void UTacSettingsScreen::BuildAudio(UTacUserSettings& Settings)
{
	AddHeading(LOCTEXT("Volume", "VOLUME"));
	const auto AddVolume = [this](const FText& Label, float& Target)
	{
		AddSlider(Label, 0.f, 100.f, 1.f, Target * 100.f, 0, [this, &Target](float Value) { Target = Value / 100.f; ApplyLive(); });
	};
	AddVolume(LOCTEXT("Master", "Master"), Settings.MasterVolume);
	AddVolume(LOCTEXT("EffectsVolume", "Weapons and effects"), Settings.EffectsVolume);
	AddVolume(LOCTEXT("Announcer", "Announcements"), Settings.AnnouncerVolume);
	AddVolume(LOCTEXT("Interface", "Interface and hit feedback"), Settings.InterfaceVolume);
	AddVolume(LOCTEXT("Ambience", "Ambience"), Settings.AmbienceVolume);
}

void UTacSettingsScreen::BuildMouse(UTacUserSettings& Settings)
{
	AddHeading(LOCTEXT("Aim", "AIM"));
	UTextBlock* Turn = MakeText(DescribeSensitivity(Settings.MouseSensitivity), ETacFont::Body, 11.f, TacStyle::TextDim, ETextJustify::Right);
	AddSlider(LOCTEXT("Sensitivity", "Sensitivity"), 0.1f, 10.f, 0.05f, Settings.MouseSensitivity, 2, [&Settings, Turn](float Value)
	{
		Settings.MouseSensitivity = Value;
		Turn->SetText(DescribeSensitivity(Value));
	}, LOCTEXT("SensitivityHint", "Raw input, no acceleration or smoothing"));
	AddRow(FText::GetEmpty(), Turn);
	AddSlider(LOCTEXT("Scoped", "Scoped sensitivity"), 0.2f, 2.f, 0.05f, Settings.ScopedSensitivity, 2, [&Settings](float Value) { Settings.ScopedSensitivity = Value; },
		LOCTEXT("ScopedHint", "1.00 keeps the speed on screen identical while zoomed"));
	AddToggle(LOCTEXT("Invert", "Invert vertical axis"), Settings.bInvertMouse, [&Settings](bool bOn) { Settings.bInvertMouse = bOn; });

	AddHeading(LOCTEXT("Movement", "MOVEMENT"));
	AddToggle(LOCTEXT("ToggleCrouch", "Crouch is a toggle"), Settings.bToggleCrouch, [&Settings](bool bOn) { Settings.bToggleCrouch = bOn; });
	AddToggle(LOCTEXT("ToggleWalk", "Walk is a toggle"), Settings.bToggleWalk, [&Settings](bool bOn) { Settings.bToggleWalk = bOn; });
}

void UTacSettingsScreen::BuildKeys(UTacUserSettings& Settings)
{
	AddHeading(LOCTEXT("KeysHint", "CLICK, THEN PRESS A KEY OR MOUSE BUTTON.  DELETE CLEARS, ESCAPE CANCELS."));
	for (const FTacKeyBinding& Binding : UTacContent::Get().GetInput().Bindings)
	{
		if (!Binding.bRebindable)
		{
			continue;
		}
		UTacKeyCapture* Capture = Make<UTacKeyCapture>();
		Capture->SetKey(GetBoundKey(Binding));
		Capture->OnCaptured = [this, Name = Binding.BindingName](const FKey& Key) { SetKey(Name, Key); };
		AddRow(Binding.DisplayName, Capture);
	}
}

void UTacSettingsScreen::SetKey(FName BindingName, const FKey& Key)
{
	TMap<FName, FKey>& Overrides = UTacUserSettings::Get().KeyOverrides;
	for (const FTacKeyBinding& Binding : UTacContent::Get().GetInput().Bindings)
	{
		if (Binding.BindingName == BindingName)
		{
			// Only deviations are stored, so changed defaults still reach players who never touched them.
			if (Key == Binding.DefaultKey)
			{
				Overrides.Remove(BindingName);
			}
			else
			{
				Overrides.Add(BindingName, Key);
			}
		}
		else if (Key.IsValid() && Binding.bRebindable && GetBoundKey(Binding) == Key)
		{
			Overrides.Add(Binding.BindingName, FKey());		// A key does one thing. The previous owner ends up visibly unbound.
		}
	}
	ApplyLive();
	const float Offset = Rows->GetScrollOffset();
	ShowPage(EPage::Keys);
	Rows->SetScrollOffset(Offset);
}

void UTacSettingsScreen::BuildCrosshair(UTacUserSettings& Settings)
{
	FTacCrosshairSettings& Crosshair = Settings.Crosshair;
	AddHeading(LOCTEXT("Preview", "PREVIEW"));
	Rows->AddChild(Make<UTacCrosshairPreview>());

	AddHeading(LOCTEXT("Shape", "SHAPE"));
	AddSlider(LOCTEXT("Gap", "Gap"), 0.f, 20.f, 1.f, Crosshair.Gap, 0, [&Crosshair](float Value) { Crosshair.Gap = Value; });
	AddSlider(LOCTEXT("Length", "Length"), 0.f, 30.f, 1.f, Crosshair.Length, 0, [&Crosshair](float Value) { Crosshair.Length = Value; });
	AddSlider(LOCTEXT("Thickness", "Thickness"), 1.f, 8.f, 1.f, Crosshair.Thickness, 0, [&Crosshair](float Value) { Crosshair.Thickness = Value; });
	AddToggle(LOCTEXT("Dot", "Centre dot"), Crosshair.bDot, [&Crosshair](bool bOn) { Crosshair.bDot = bOn; });
	AddToggle(LOCTEXT("Outline", "Outline"), Crosshair.bOutline, [&Crosshair](bool bOn) { Crosshair.bOutline = bOn; });

	AddHeading(LOCTEXT("Behaviour", "COLOR AND BEHAVIOR"));
	TArray<FText> Names;
	int32 Selected = 0;
	for (int32 Index = 0; Index < GetCrosshairColors().Num(); ++Index)
	{
		const FCrosshairColor& Entry = GetCrosshairColors()[Index];
		Names.Add(Entry.Name);
		Selected = Entry.Color.CopyWithNewOpacity(1.f).Equals(Crosshair.Color.CopyWithNewOpacity(1.f), 0.02f) ? Index : Selected;
	}
	AddChoice(LOCTEXT("Color", "Color"), Names, Selected, [&Crosshair](int32 Index) { Crosshair.Color = GetCrosshairColors()[Index].Color.CopyWithNewOpacity(Crosshair.Color.A); });
	AddSlider(LOCTEXT("Opacity", "Opacity"), 20.f, 100.f, 5.f, Crosshair.Color.A * 100.f, 0, [&Crosshair](float Value) { Crosshair.Color.A = Value / 100.f; });
	AddToggle(LOCTEXT("Dynamic", "Show inaccuracy"), Crosshair.bDynamic, [&Crosshair](bool bOn) { Crosshair.bDynamic = bOn; }, LOCTEXT("DynamicHint", "The gap opens to the true spread of the weapon"));
}

#undef LOCTEXT_NAMESPACE
