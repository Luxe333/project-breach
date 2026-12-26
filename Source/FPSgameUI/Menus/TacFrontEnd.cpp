#include "Menus/TacFrontEnd.h"

#include "Components/EditableTextBox.h"
#include "Components/ScrollBox.h"
#include "Core/TacContent.h"
#include "Data/TacItemDefinition.h"
#include "Data/TacMatchRules.h"
#include "Data/TacPresentationSet.h"
#include "Engine/GameInstance.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Match/TacTravel.h"
#include "Menus/TacInventory.h"
#include "Menus/TacSettingsScreen.h"
#include "Misc/ConfigCacheIni.h"
#include "Online/TacOnlineServices.h"
#include "Player/TacReplayController.h"
#include "Settings/TacProjectSettings.h"
#include "Settings/TacUserSettings.h"
#include "Widgets/TacControls.h"
#include "Widgets/TacGauge.h"

#define LOCTEXT_NAMESPACE "TacFrontEnd"

namespace
{
	constexpr float PageWidth = 1180.f;
	constexpr float PageHeight = 780.f;
	constexpr int32 MaxNameLength = 20;
	constexpr int32 MaxPresetItems = 8;
	constexpr int32 MaxReplaysShown = 4;
	// A browser can't host a match or reach a server without a relay, so the web build plays offline only.
	constexpr bool bOnlinePlay = !PLATFORM_WASM;

	UTacOnlineSubsystem* GetOnline(const UUserWidget& Widget)
	{
		return UGameInstance::GetSubsystem<UTacOnlineSubsystem>(Widget.GetGameInstance());
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Page frame
// ---------------------------------------------------------------------------------------------------------------------

UWidget* UTacMenuPage::MakePage(const FText& Title, const FText& Subtitle, UWidget* Content)
{
	UVerticalBox* Column = Make<UVerticalBox>();
	Add(Column, MakeText(Title, ETacFont::Display, 28.f));
	Add(Column, MakeText(Subtitle, ETacFont::Body, 12.f, TacStyle::TextDim));
	Add(Column, MakeRule(1.f, 1.f), FMargin(0.f, 14.f, 0.f, 20.f));
	Add(Column, Content, FMargin(), HAlign_Fill, 1.f);
	return MakeSized(MakePlate(Column, TacStyle::PlateSolid, FMargin(32.f, 26.f)), PageWidth, PageHeight);
}

UEditableTextBox* UTacMenuPage::MakeField(const FText& Hint, float Width, bool bPassword)
{
	UEditableTextBox* Field = Make<UEditableTextBox>();
	FEditableTextBoxStyle Style = FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
	FSlateBrush Surface = *TacStyle::GetFill();
	Surface.TintColor = FSlateColor(TacStyle::PlateRaised);
	FSlateBrush Lit = Surface;
	Lit.TintColor = FSlateColor(TacStyle::PlateHover);
	Style.SetBackgroundImageNormal(Surface).SetBackgroundImageHovered(Lit).SetBackgroundImageFocused(Lit).SetBackgroundImageReadOnly(Surface);
	Style.SetBackgroundColor(FLinearColor::White);
	Style.SetForegroundColor(FSlateColor(TacStyle::Text)).SetFocusedForegroundColor(FSlateColor(TacStyle::Text));
	Style.SetPadding(FMargin(12.f, 8.f));
	Style.TextStyle.SetFont(TacStyle::GetFont(ETacFont::Strong, 13.f)).SetColorAndOpacity(FSlateColor(TacStyle::Text)).SetSelectedBackgroundColor(FSlateColor(TacStyle::Accent));
	Field->SetWidgetStyle(Style);
	Field->SetHintText(Hint);
	Field->SetIsPassword(bPassword);
	Field->SetMinDesiredWidth(Width);
	return Field;
}

// ---------------------------------------------------------------------------------------------------------------------
// Play
// ---------------------------------------------------------------------------------------------------------------------

UWidget* UTacPlayPage::BuildMatchColumn()
{
	UHorizontalBox* Modes = Make<UHorizontalBox>();
	const FText Names[] = { LOCTEXT("Competitive", "COMPETITIVE"), LOCTEXT("Casual", "CASUAL"), LOCTEXT("Practice", "PRACTICE") };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Names); ++Index)
	{
		UTacButton* Button = Make<UTacButton>();
		Button->SetLabel(Names[Index]);
		Button->OnPressed = [this, Index]() { SelectMode(static_cast<EMode>(Index)); };
		ModeButtons.Add(Button);
		Add(Modes, Button, FMargin(0.f, 0.f, 6.f, 0.f), VAlign_Center, 1.f);
	}
	ModeText = MakeParagraph(FText::GetEmpty(), 12.5f, 640.f);

	const auto MakeOption = [this](const FText& Label, UWidget* Control)
	{
		UHorizontalBox* Row = Make<UHorizontalBox>();
		Add(Row, MakeText(Label, ETacFont::Strong, 13.f), FMargin(), VAlign_Center, 1.f);
		Add(Row, Control);
		return MakeSized(Row, 0.f, 44.f);
	};
	Skill = Make<UTacChoice>();
	Skill->SetOptions({ LOCTEXT("Easy", "Recruit"), LOCTEXT("Normal", "Regular"), LOCTEXT("Hard", "Veteran") }, 1);
	Bots = Make<UTacChoice>();
	Bots->SetOptions({ LOCTEXT("NoBots", "No bots"), LOCTEXT("Two", "2 per team"), LOCTEXT("Three", "3 per team"), LOCTEXT("Four", "4 per team"), LOCTEXT("Five", "5 per team") }, 4);
	Host = Make<UTacChoice>();
	Host->SetOptions({ LOCTEXT("Offline", "Offline"), LOCTEXT("Lobby", "Private lobby") }, 0);
	LobbyPassword = MakeField(LOCTEXT("PasswordHint", "optional"), 300.f);

	UVerticalBox* Options = Make<UVerticalBox>();
	Add(Options, MakeOption(LOCTEXT("SkillLabel", "Bot skill"), Skill));
	Add(Options, MakeOption(LOCTEXT("BotsLabel", "Fill teams with bots"), Bots));
	if (bOnlinePlay)
	{
		Add(Options, MakeOption(LOCTEXT("HostLabel", "Players from the network"), Host));
		Add(Options, MakeOption(LOCTEXT("PasswordLabel", "Lobby password"), LobbyPassword));
	}
	MatchOptions = Options;

	UTacButton* StartButton = Make<UTacButton>();
	StartButton->SetLabel(LOCTEXT("Start", "START"));
	StartButton->SetFontSize(22.f);
	StartButton->SetPrimary(true);
	StartButton->OnPressed = [this]() { Start(); };

	UVerticalBox* Column = Make<UVerticalBox>();
	Add(Column, MakeSection(LOCTEXT("Mode", "MODE")), FMargin(0.f, 0.f, 0.f, 8.f));
	Add(Column, Modes);
	Add(Column, MakeSized(ModeText, 0.f, 66.f), FMargin(2.f, 12.f, 0.f, 10.f));
	Add(Column, MakeSection(LOCTEXT("Options", "OPTIONS")), FMargin(0.f, 0.f, 0.f, 8.f));
	Add(Column, MatchOptions);
	Add(Column, MakeSpace(1.f, 1.f), FMargin(), HAlign_Fill, 1.f);
	Add(Column, MakeSized(StartButton, 0.f, 60.f));
	return Column;
}

UWidget* UTacPlayPage::BuildNetworkColumn()
{
	RankedButton = Make<UTacButton>();
	RankedButton->SetLabel(LOCTEXT("Ranked", "RANKED"));
	RankedButton->OnPressed = [this]() { GetOnline(*this)->GetMatchmaking().StartSearch(ETacQueue::Ranked, GetOnline(*this)->GetProfiles().GetProfile().Rating); };
	CasualButton = Make<UTacButton>();
	CasualButton->SetLabel(LOCTEXT("CasualQueue", "CASUAL"));
	CasualButton->OnPressed = [this]() { GetOnline(*this)->GetMatchmaking().StartSearch(ETacQueue::Casual, GetOnline(*this)->GetProfiles().GetProfile().Rating); };
	ServiceMessage = MakeParagraph(FText::GetEmpty(), 11.5f, 376.f);
	UHorizontalBox* Queues = Make<UHorizontalBox>();
	Add(Queues, RankedButton, FMargin(0.f, 0.f, 6.f, 0.f), VAlign_Center, 1.f);
	Add(Queues, CasualButton, FMargin(), VAlign_Center, 1.f);

	Address = MakeField(LOCTEXT("AddressHint", "192.168.0.10:7777"), 320.f);
	JoinPassword = MakeField(LOCTEXT("JoinPasswordHint", "password, if any"), 320.f);
	JoinMessage = MakeText(FText::GetEmpty(), ETacFont::Body, 11.5f, TacStyle::Amber);
	UTacButton* JoinButton = Make<UTacButton>();
	JoinButton->SetLabel(LOCTEXT("Join", "JOIN"));
	JoinButton->OnPressed = [this]() { Join(); };

	UVerticalBox* Column = Make<UVerticalBox>();
	Add(Column, MakeSection(LOCTEXT("Direct", "JOIN A SERVER")), FMargin(0.f, 0.f, 0.f, 8.f));
	Add(Column, Address, FMargin(0.f, 0.f, 0.f, 6.f));
	Add(Column, JoinPassword, FMargin(0.f, 0.f, 0.f, 6.f));
	Add(Column, JoinButton);
	Add(Column, MakeSized(JoinMessage, 0.f, 18.f), FMargin(2.f, 6.f, 0.f, 18.f));
	Add(Column, MakeSection(LOCTEXT("Matchmaking", "MATCHMAKING")), FMargin(0.f, 0.f, 0.f, 8.f));
	Add(Column, Queues);
	Add(Column, ServiceMessage, FMargin(2.f, 10.f, 0.f, 0.f));
	return Column;
}

UWidget* UTacPlayPage::Build()
{
	UHorizontalBox* Columns = Make<UHorizontalBox>();
	Add(Columns, BuildMatchColumn(), FMargin(), VAlign_Fill, 1.f);
	// The column is built either way, so the rest of the page can count on its widgets.
	UWidget* NetworkColumn = BuildNetworkColumn();
	if (bOnlinePlay)
	{
		Add(Columns, MakeRule(1.f, 1.f), FMargin(32.f, 0.f), VAlign_Fill);
		Add(Columns, MakeSized(NetworkColumn, 380.f, 0.f), FMargin(), VAlign_Fill);
	}
	const TArray<FTacMapEntry>& Maps = UTacProjectSettings::Get().Maps;
	return MakePage(LOCTEXT("PlayTitle", "PLAY"), Maps.Num() > 0 ? FText::Format(LOCTEXT("PlaySubtitle", "{0}: {1}"), Maps[0].DisplayName, Maps[0].Description) : FText::GetEmpty(), Columns);
}

void UTacPlayPage::Open()
{
	SelectMode(Mode);
	JoinMessage->SetText(FText::GetEmpty());
	FText Reason;
	const UTacOnlineSubsystem* Online = GetOnline(*this);
	const bool bAvailable = Online && Online->GetMatchmaking().IsAvailable(Reason);
	RankedButton->SetInteractive(bAvailable);
	CasualButton->SetInteractive(bAvailable);
	ServiceMessage->SetText(Reason);
}

void UTacPlayPage::ShowMessage(const FText& Message)
{
	JoinMessage->SetText(Message);
}

void UTacPlayPage::SelectMode(EMode NewMode)
{
	Mode = NewMode;
	for (int32 Index = 0; Index < ModeButtons.Num(); ++Index)
	{
		ModeButtons[Index]->SetSelected(Index == static_cast<int32>(Mode));
	}
	switch (Mode)
	{
	case EMode::Casual:		ModeText->SetText(LOCTEXT("CasualText", "Shorter halves, first to 6. More money, no friendly fire, no overtime.")); break;
	case EMode::Practice:	ModeText->SetText(LOCTEXT("PracticeText", "Dry Dock Range. Fixed distances, moving targets, a wall of materials to shoot through. Everything is free.")); break;
	default:				ModeText->SetText(LOCTEXT("CompetitiveText", "Five against five, first to 9. Sides change after 8 rounds. Full economy, friendly fire, overtime.")); break;
	}
	SetShown(*MatchOptions, Mode != EMode::Practice);
}

void UTacPlayPage::Start()
{
	const TArray<FTacMapEntry>& Maps = UTacProjectSettings::Get().Maps;
	const int32 MapIndex = Mode == EMode::Practice ? 1 : 0;
	if (!Maps.IsValidIndex(MapIndex))
	{
		return;
	}
	FTacMatchSetup Setup;
	Setup.Map = Maps[MapIndex].Map;
	if (Mode == EMode::Practice)
	{
		Setup.Rules = TEXT("DA_Rules_Practice");
		Setup.BotsPerTeam = 0;
	}
	else
	{
		Setup.Rules = Mode == EMode::Casual ? TEXT("DA_Rules_Casual") : TEXT("DA_Rules_Competitive");
		Setup.BotsPerTeam = Bots->GetIndex() == 0 ? 0 : Bots->GetIndex() + 1;
		Setup.BotSkill = Skill->GetIndex();
		Setup.bHost = bOnlinePlay && Host->GetIndex() == 1;
		Setup.Password = LobbyPassword->GetText().ToString();
		Setup.bRecord = UTacUserSettings::Get().bRecordMatches;
	}
	TacTravel::StartMatch(this, Setup);
}

void UTacPlayPage::Join()
{
	const bool bValid = GetOwningPlayer() && TacTravel::Join(*GetOwningPlayer(), Address->GetText().ToString(), JoinPassword->GetText().ToString());
	JoinMessage->SetText(bValid ? LOCTEXT("Connecting", "Connecting...") : LOCTEXT("BadAddress", "Enter an address such as 192.168.0.10:7777"));
}

// ---------------------------------------------------------------------------------------------------------------------
// Loadout
// ---------------------------------------------------------------------------------------------------------------------

UWidget* UTacLoadoutPage::Build()
{
	UHorizontalBox* Presets = Make<UHorizontalBox>();
	for (int32 Index = 0; Index < UTacUserSettings::NumPresets; ++Index)
	{
		UTacButton* Button = Make<UTacButton>();
		Button->OnPressed = [this, Index]() { SelectPreset(Index); };
		PresetButtons.Add(Button);
		Add(Presets, Button, FMargin(0.f, 0.f, 8.f, 0.f), VAlign_Center, 1.f);
	}

	NameField = MakeField(LOCTEXT("PresetName", "name"), 300.f);
	Chosen = Make<UVerticalBox>();
	Total = MakeText(FText::GetEmpty(), ETacFont::Display, 22.f, TacStyle::Good);
	UVerticalBox* Left = Make<UVerticalBox>();
	Add(Left, MakeSection(LOCTEXT("Name", "NAME")), FMargin(0.f, 0.f, 0.f, 6.f));
	Add(Left, NameField, FMargin(0.f, 0.f, 0.f, 18.f));
	Add(Left, MakeSection(LOCTEXT("Order", "BOUGHT IN THIS ORDER, AS FAR AS THE FUNDS REACH")), FMargin(0.f, 0.f, 0.f, 6.f));
	Add(Left, Chosen, FMargin(), HAlign_Fill, 1.f);
	Add(Left, Total);

	Available = Make<UVerticalBox>();
	UScrollBox* Scroll = Make<UScrollBox>();
	Scroll->SetScrollbarThickness(FVector2D(5.0, 5.0));
	Scroll->AddChild(Available);
	UVerticalBox* Right = Make<UVerticalBox>();
	Add(Right, MakeSection(LOCTEXT("Add", "CLICK TO ADD")), FMargin(0.f, 0.f, 0.f, 6.f));
	Add(Right, Scroll, FMargin(), HAlign_Fill, 1.f);

	UHorizontalBox* Columns = Make<UHorizontalBox>();
	Add(Columns, Left, FMargin(0.f, 0.f, 36.f, 0.f), VAlign_Fill, 1.f);
	Add(Columns, Right, FMargin(), VAlign_Fill, 1.f);
	UVerticalBox* Content = Make<UVerticalBox>();
	Add(Content, Presets, FMargin(0.f, 0.f, 0.f, 22.f));
	Add(Content, Columns, FMargin(), HAlign_Fill, 1.f);
	return MakePage(LOCTEXT("LoadoutTitle", "LOADOUT"), LOCTEXT("LoadoutSubtitle", "Three saved orders for the supply menu. One click there buys the whole list."), Content);
}

void UTacLoadoutPage::Open()
{
	// Everything that can be bought, by category. Built once: the catalog does not change while the game runs.
	if (Available->GetChildrenCount() == 0)
	{
		ETacItemCategory Last = ETacItemCategory::Equipment;
		bool bFirst = true;
		TArray<const UTacItemDefinition*> Items;
		for (const UTacItemDefinition* Item : UTacContent::Get().GetCatalog().Items)
		{
			if (Item && Item->Price > 0)
			{
				Items.Add(Item);
			}
		}
		Items.StableSort([](const UTacItemDefinition& A, const UTacItemDefinition& B) { return A.Category < B.Category; });
		for (const UTacItemDefinition* Item : Items)
		{
			if (bFirst || Item->Category != Last)
			{
				Add(Available, MakeSection(TacStyle::GetCategoryName(Item->Category)), FMargin(0.f, bFirst ? 6.f : 12.f, 0.f, 5.f));
				Last = Item->Category;
				bFirst = false;
			}
			UTacButton* Button = Make<UTacButton>();
			Button->SetLabel(Item->DisplayName);
			Button->SetFontSize(13.f);
			Button->SetNote(TacStyle::FormatFunds(Item->Price));
			Button->OnPressed = [this, Name = Item->GetFName()]() { AddItem(Name); };
			Add(Available, Button, FMargin(0.f, 0.f, 8.f, 3.f));
		}
	}
	SelectPreset(Current);
}

void UTacLoadoutPage::Close()
{
	FTacBuyPreset& Preset = UTacUserSettings::Get().BuyPresets[Current];
	const FString Name = NameField->GetText().ToString().TrimStartAndEnd().Left(MaxNameLength);
	if (!Name.IsEmpty())
	{
		Preset.Name = Name;
	}
	UTacUserSettings::Get().SaveSettings();
}

void UTacLoadoutPage::SelectPreset(int32 Index)
{
	if (Index != Current)
	{
		Close();
	}
	Current = FMath::Clamp(Index, 0, UTacUserSettings::NumPresets - 1);
	NameField->SetText(FText::FromString(UTacUserSettings::Get().BuyPresets[Current].Name));
	Refresh();
}

void UTacLoadoutPage::AddItem(FName Item)
{
	TArray<FName>& Items = UTacUserSettings::Get().BuyPresets[Current].Items;
	if (Items.Num() >= MaxPresetItems)
	{
		PlayDenied();
		return;
	}
	Items.Add(Item);
	Refresh();
}

void UTacLoadoutPage::RemoveItem(int32 Position)
{
	TArray<FName>& Items = UTacUserSettings::Get().BuyPresets[Current].Items;
	if (Items.IsValidIndex(Position))
	{
		Items.RemoveAt(Position);
		Refresh();
	}
}

void UTacLoadoutPage::Refresh()
{
	const TArray<FTacBuyPreset>& Presets = UTacUserSettings::Get().BuyPresets;
	for (int32 Index = 0; Index < PresetButtons.Num(); ++Index)
	{
		PresetButtons[Index]->SetLabel(FText::FromString(Presets[Index].Name.ToUpper()));
		PresetButtons[Index]->SetSelected(Index == Current);
	}

	Chosen->ClearChildren();
	int32 Sum = 0;
	const TArray<FName>& Items = Presets[Current].Items;
	for (int32 Position = 0; Position < Items.Num(); ++Position)
	{
		const UTacItemDefinition* Item = UTacContent::Get().GetCatalog().FindByName(Items[Position]);
		if (!Item)
		{
			continue;
		}
		Sum += Item->Price;
		UImage* Icon = MakeItemIcon(26.f);
		SetItemIcon(*Icon, Item, 26.f);
		UOverlay* Picture = Make<UOverlay>();
		Add(Picture, Icon, HAlign_Center, VAlign_Center);
		UTacButton* Remove = Make<UTacButton>();
		Remove->SetLabel(Item->DisplayName);
		Remove->SetFontSize(14.f);
		Remove->SetNote(LOCTEXT("Remove", "remove"));
		Remove->OnPressed = [this, Position]() { RemoveItem(Position); };
		UHorizontalBox* Row = Make<UHorizontalBox>();
		Add(Row, MakeSized(MakePlate(Picture, TacStyle::PlateRaised, FMargin(4.f)), 92.f, 38.f), FMargin(0.f, 0.f, 4.f, 0.f), VAlign_Fill);
		Add(Row, Remove, FMargin(), VAlign_Fill, 1.f);
		Add(Chosen, Row, FMargin(0.f, 0.f, 0.f, 4.f));
	}
	Total->SetText(TacStyle::FormatFunds(Sum));
}

// ---------------------------------------------------------------------------------------------------------------------
// Profile
// ---------------------------------------------------------------------------------------------------------------------

UWidget* UTacProfilePage::Build()
{
	NameField = MakeField(LOCTEXT("PlayerName", "player name"), 340.f);
	Career = Make<UVerticalBox>();
	UVerticalBox* Left = Make<UVerticalBox>();
	Add(Left, MakeSection(LOCTEXT("NameLabel", "NAME")), FMargin(0.f, 0.f, 0.f, 6.f));
	Add(Left, NameField, FMargin(0.f, 0.f, 0.f, 22.f));
	Add(Left, Career);

	History = Make<UVerticalBox>();
	UScrollBox* Scroll = Make<UScrollBox>();
	Scroll->SetScrollbarThickness(FVector2D(5.0, 5.0));
	Scroll->AddChild(History);
	Replays = Make<UVerticalBox>();
	UTacChoice* Record = Make<UTacChoice>();
	Record->SetOptions({ LOCTEXT("RecordOff", "Off"), LOCTEXT("RecordOn", "On") }, UTacUserSettings::Get().bRecordMatches ? 1 : 0);
	Record->OnChanged = [](int32 Index)
	{
		UTacUserSettings::Get().bRecordMatches = Index == 1;
		UTacUserSettings::Get().SaveSettings();
	};
	UHorizontalBox* RecordRow = Make<UHorizontalBox>();
	Add(RecordRow, MakeText(LOCTEXT("RecordLabel", "Record matches I host"), ETacFont::Strong, 13.f), FMargin(), VAlign_Center, 1.f);
	Add(RecordRow, Record);

	UVerticalBox* Right = Make<UVerticalBox>();
	Add(Right, MakeSection(LOCTEXT("Recent", "RECENT MATCHES")), FMargin(0.f, 0.f, 0.f, 6.f));
	Add(Right, Scroll, FMargin(), HAlign_Fill, 1.f);
	Add(Right, MakeSection(LOCTEXT("Replays", "REPLAYS")), FMargin(0.f, 14.f, 0.f, 6.f));
	Add(Right, RecordRow, FMargin(0.f, 0.f, 0.f, 6.f));
	Add(Right, Replays);

	UHorizontalBox* Columns = Make<UHorizontalBox>();
	Add(Columns, MakeSized(Left, 440.f, 0.f), FMargin(0.f, 0.f, 36.f, 0.f), VAlign_Fill);
	Add(Columns, Right, FMargin(), VAlign_Fill, 1.f);
	return MakePage(LOCTEXT("ProfileTitle", "PROFILE"), LOCTEXT("ProfileSubtitle", "Career and statistics"), Columns);
}

void UTacProfilePage::AddFact(UHorizontalBox* Row, const FText& Label, const FText& Value)
{
	UVerticalBox* Cell = Make<UVerticalBox>();
	Add(Cell, MakeText(Value, ETacFont::Display, 22.f));
	Add(Cell, MakeText(Label, ETacFont::Body, 11.f, TacStyle::TextDim));
	Add(Row, MakePlate(Cell, TacStyle::PlateRaised, FMargin(14.f, 8.f)), FMargin(0.f, 0.f, 6.f, 6.f), VAlign_Fill, 1.f);
}

UWidget* UTacProfilePage::MakeHistoryRow(const FTacMatchRecord& Record)
{
	const FLinearColor Color = Record.IsDraw() ? TacStyle::TextDim : (Record.IsWin() ? TacStyle::Good : TacStyle::Danger);
	UHorizontalBox* Row = Make<UHorizontalBox>();
	Add(Row, MakeRule(3.f, 34.f, Color), FMargin(0.f, 0.f, 12.f, 0.f), VAlign_Fill);
	Add(Row, MakeSized(MakeText(FText::Format(LOCTEXT("Result", "{0} : {1}"), Record.OwnScore, Record.OtherScore), ETacFont::Display, 18.f, Color), 84.f, 0.f));
	UVerticalBox* Lines = Make<UVerticalBox>();
	Add(Lines, MakeText(FText::Format(LOCTEXT("Where", "{0}, {1}"), FText::FromString(Record.Rules), FText::AsDateTime(Record.FinishedUtc, EDateTimeStyle::Short)), ETacFont::Strong, 12.f));
	Add(Lines, MakeText(Record.Humans > 1 ? FText::Format(LOCTEXT("Humans", "{0} players"), Record.Humans) : LOCTEXT("AgainstBots", "Against bots"), ETacFont::Body, 10.5f, TacStyle::TextDim));
	Add(Row, Lines, FMargin(), VAlign_Center, 1.f);
	Add(Row, MakeText(FText::Format(LOCTEXT("Kda", "{0} / {1} / {2}"), Record.Stats.Kills, Record.Stats.Deaths, Record.Stats.Assists), ETacFont::Display, 15.f), FMargin(0.f, 0.f, 14.f, 0.f));
	return MakePlate(Row, TacStyle::PlateRaised, FMargin(0.f, 4.f));
}

void UTacProfilePage::ListReplays()
{
	Replays->ClearChildren();
	const TArray<FTacReplayFile> Files = ATacReplayController::FindReplays();
	for (int32 Index = 0; Index < FMath::Min(Files.Num(), MaxReplaysShown); ++Index)
	{
		UTacButton* Button = Make<UTacButton>();
		Button->SetLabel(FText::AsDateTime(Files[Index].Recorded, EDateTimeStyle::Medium, EDateTimeStyle::Short));
		Button->SetFontSize(13.f);
		Button->SetNote(FText::AsMemory(Files[Index].Size));
		Button->OnPressed = [this, Name = Files[Index].Name]() { GetGameInstance()->PlayReplay(Name); };
		Add(Replays, Button, FMargin(0.f, 0.f, 0.f, 3.f));
	}
	if (Files.Num() == 0)
	{
		Add(Replays, MakeText(LOCTEXT("NoReplays", "Nothing recorded yet."), ETacFont::Body, 12.f, TacStyle::TextDim));
	}
}

void UTacProfilePage::Open()
{
	ListReplays();
	NameField->SetText(FText::FromString(UTacUserSettings::Get().PlayerName));
	Career->ClearChildren();
	History->ClearChildren();
	const UTacOnlineSubsystem* Online = GetOnline(*this);
	if (!Online)
	{
		return;
	}
	const FTacProfile& Profile = Online->GetProfiles().GetProfile();
	const FTacCombatStats& Totals = Profile.Totals;

	const TacRating::FRank Rank = TacRating::GetRank(Profile.Rating);
	UTacGauge* Progress = Make<UTacGauge>();
	Progress->Setup(440.f, 6.f, 20);
	Progress->SetFraction(Rank.Ceiling > Rank.Floor ? (Profile.Rating - Rank.Floor) / (Rank.Ceiling - Rank.Floor) : 1.f);
	UHorizontalBox* RankRow = Make<UHorizontalBox>();
	Add(RankRow, MakeText(Rank.Name.ToUpper(), ETacFont::Display, 26.f, TacStyle::Accent), FMargin(), VAlign_Center, 1.f);
	Add(RankRow, MakeText(FText::AsNumber(FMath::RoundToInt(Profile.Rating)), ETacFont::Display, 26.f));
	Add(Career, MakeSection(LOCTEXT("Rating", "RATING")), FMargin(0.f, 0.f, 0.f, 4.f));
	Add(Career, RankRow);
	Add(Career, Progress, FMargin(0.f, 4.f, 0.f, 6.f));
	// Never let a local number look like an official rank.
	Add(Career, MakeText(FText::Format(LOCTEXT("Unofficial", "Unofficial. {0}"), Online->GetProfiles().GetSourceName()), ETacFont::Body, 11.f, TacStyle::TextDim), FMargin(0.f, 0.f, 0.f, 22.f));

	const auto Ratio = [](int32 Part, int32 Whole, int32 Digits)
	{
		FNumberFormattingOptions Format;
		Format.SetMaximumFractionalDigits(Digits).SetMinimumFractionalDigits(Digits);
		return FText::AsNumber(static_cast<float>(Part) / FMath::Max(1, Whole), &Format);
	};
	UHorizontalBox* First = Make<UHorizontalBox>();
	AddFact(First, LOCTEXT("Matches", "Matches"), FText::AsNumber(Profile.Matches));
	AddFact(First, LOCTEXT("WinRate", "Won"), FText::AsPercent(static_cast<float>(Profile.Wins) / FMath::Max(1, Profile.Matches)));
	AddFact(First, LOCTEXT("KillDeath", "K / D"), Ratio(Totals.Kills, Totals.Deaths, 2));
	UHorizontalBox* Second = Make<UHorizontalBox>();
	AddFact(Second, LOCTEXT("Eliminations", "Eliminations"), FText::AsNumber(Totals.Kills));
	AddFact(Second, LOCTEXT("Headshots", "Headshots"), FText::AsPercent(static_cast<float>(Totals.HeadshotKills) / FMath::Max(1, Totals.Kills)));
	AddFact(Second, LOCTEXT("Objectives", "Objectives"), FText::AsNumber(Totals.Objectives));
	Add(Career, MakeSection(LOCTEXT("Career", "CAREER")), FMargin(0.f, 0.f, 0.f, 6.f));
	Add(Career, First);
	Add(Career, Second);

	for (const FTacMatchRecord& Record : Profile.History)
	{
		Add(History, MakeHistoryRow(Record), FMargin(0.f, 0.f, 8.f, 4.f));
	}
	if (Profile.History.Num() == 0)
	{
		Add(History, MakeText(LOCTEXT("NoMatches", "No finished matches yet."), ETacFont::Body, 12.f, TacStyle::TextDim));
	}
}

void UTacProfilePage::Close()
{
	UTacUserSettings& Settings = UTacUserSettings::Get();
	const FString Name = NameField->GetText().ToString().TrimStartAndEnd().Left(MaxNameLength);
	if (Name != Settings.PlayerName)
	{
		Settings.PlayerName = Name;
		Settings.SaveSettings();
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Factions
// ---------------------------------------------------------------------------------------------------------------------

UWidget* UTacFactionsPage::Build()
{
	UHorizontalBox* Columns = Make<UHorizontalBox>();
	for (const ETacSide Side : { ETacSide::Attack, ETacSide::Defense })
	{
		const UTacFactionDefinition& Faction = UTacContent::Get().GetFaction(Side);
		UOverlay* Crest = Make<UOverlay>();
		Add(Crest, MakeHatch(TacStyle::WithAlpha(Faction.PrimaryColor, 0.1f)));
		Add(Crest, MakeGlyph(Side == ETacSide::Attack ? ETacGlyph::Cutwater : ETacGlyph::Tidewall, 150.f, Faction.PrimaryColor), HAlign_Center, VAlign_Center);
		UTextBlock* Story = MakeParagraph(Faction.Description, 14.f, 530.f, TacStyle::Text);
		UTextBlock* Goal = MakeParagraph(Side == ETacSide::Attack
			? LOCTEXT("AttackGoal", "Attack. Carry the Breach Core into the Pumphouse or the Gantry, seat it and keep the guard away until it has cut through.")
			: LOCTEXT("DefenseGoal", "Defend. Hold both facilities until time runs out, or purge the Core once it has been seated."), 13.f, 530.f);
		UVerticalBox* Column = Make<UVerticalBox>();
		Add(Column, MakeSized(Crest, 0.f, 250.f), FMargin(0.f, 0.f, 0.f, 20.f));
		Add(Column, MakeText(Faction.DisplayName, ETacFont::Display, 30.f, Faction.PrimaryColor));
		Add(Column, Story, FMargin(0.f, 6.f, 0.f, 16.f));
		Add(Column, Goal);
		Add(Columns, Column, Side == ETacSide::Attack ? FMargin(0.f, 0.f, 20.f, 0.f) : FMargin(20.f, 0.f, 0.f, 0.f), VAlign_Fill, 1.f);
	}
	return MakePage(LOCTEXT("FactionsTitle", "FACTIONS"), LOCTEXT("FactionsSubtitle", "Every team plays both sides in a match."), Columns);
}

// ---------------------------------------------------------------------------------------------------------------------
// Main menu
// ---------------------------------------------------------------------------------------------------------------------

UWidget* UTacFrontEnd::Build()
{
	UHorizontalBox* Brand = Make<UHorizontalBox>();
	Add(Brand, MakeGlyph(ETacGlyph::Mark, 54.f, TacStyle::Accent), FMargin(0.f, 0.f, 16.f, 0.f));
	Add(Brand, MakeText(UTacProjectSettings::Get().GameTitle, ETacFont::Display, 34.f));

	UVerticalBox* Sidebar = Make<UVerticalBox>();
	Add(Sidebar, Brand, FMargin(0.f, 0.f, 0.f, 44.f));

	Settings = Make<UTacSettingsScreen>();
	Settings->OnClosed = [this]() { ShowPage(INDEX_NONE); };
	Pages = { Make<UTacPlayPage>(), Make<UTacLoadoutPage>(), Make<UTacInventoryPage>(), Make<UTacProfilePage>(), Make<UTacFactionsPage>(), Settings };
	const FText Names[] = { LOCTEXT("Play", "PLAY"), LOCTEXT("Loadout", "LOADOUT"), LOCTEXT("Inventory", "INVENTORY"), LOCTEXT("Profile", "PROFILE"), LOCTEXT("Factions", "FACTIONS"), LOCTEXT("Settings", "SETTINGS") };
	for (int32 Index = 0; Index < Pages.Num(); ++Index)
	{
		UTacButton* Button = Make<UTacButton>();
		Button->SetLabel(Names[Index]);
		Button->SetFontSize(21.f);
		Button->OnPressed = [this, Index]() { ShowPage(Index == Current ? INDEX_NONE : Index); };
		Buttons.Add(Button);
		Add(Sidebar, Button, FMargin(0.f, 0.f, 0.f, 5.f));
	}
	UTacButton* Quit = Make<UTacButton>();
	Quit->SetLabel(LOCTEXT("Quit", "QUIT"));
	Quit->SetFontSize(21.f);
	Quit->OnPressed = [this]() { UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false); };
	Add(Sidebar, Quit, FMargin(0.f, 18.f, 0.f, 0.f));

	FString Version;
	GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Version, GGameIni);

	UCanvasPanel* Canvas = Make<UCanvasPanel>();
	Place(Canvas, MakeSized(Sidebar, 340.f, 0.f), FVector2D(0.0, 0.5), FVector2D(0.0, 0.5), FVector2D(96.0, -20.0));
	for (UTacWidget* Page : Pages)
	{
		Place(Canvas, Page, FVector2D(1.0, 0.5), FVector2D(1.0, 0.5), FVector2D(-96.0, 0.0));
		SetShown(*Page, false);
	}
	Place(Canvas, MakeText(FText::Format(LOCTEXT("Version", "Version {0}"), FText::FromString(Version)), ETacFont::Body, 10.f, TacStyle::TextFaint), FVector2D(0.0, 1.0), FVector2D(0.0, 1.0), FVector2D(96.0, -28.0));
	return Canvas;
}

void UTacFrontEnd::NativeConstruct()
{
	Super::NativeConstruct();
	// A failed connection leads back here. Say why, on the page where it can be fixed.
	UTacOnlineSubsystem* Online = GetOnline(*this);
	const FText Error = Online ? Online->TakeConnectionError() : FText::GetEmpty();
	if (!Error.IsEmpty())
	{
		ShowPage(0);
		CastChecked<UTacPlayPage>(Pages[0])->ShowMessage(Error);
	}
}

void UTacFrontEnd::ShowPage(int32 Index)
{
	const int32 Next = Pages.IsValidIndex(Index) ? Index : INDEX_NONE;
	if (Next == Current)
	{
		return;
	}
	if (Pages.IsValidIndex(Current))
	{
		if (UTacMenuPage* Page = Cast<UTacMenuPage>(Pages[Current]))
		{
			Page->Close();
		}
		else if (Pages[Current] == Settings)
		{
			Settings->Commit();
		}
		SetShown(*Pages[Current], false);
		Buttons[Current]->SetSelected(false);
	}
	Current = Next;
	if (Current != INDEX_NONE)
	{
		SetShown(*Pages[Current], true);
		Buttons[Current]->SetSelected(true);
		if (UTacMenuPage* Page = Cast<UTacMenuPage>(Pages[Current]))
		{
			Page->Open();
		}
		else
		{
			Settings->Open();
		}
	}
}

#undef LOCTEXT_NAMESPACE
