#pragma once

#include "Widgets/TacWidget.h"
#include "TacFrontEnd.generated.h"

class UEditableTextBox;
class UTacButton;
class UTacChoice;
class UTacSettingsScreen;
struct FTacMatchRecord;

/** Base of the pages on the right hand side of the main menu. */
UCLASS(Abstract)
class FPSGAMEUI_API UTacMenuPage : public UTacWidget
{
	GENERATED_BODY()

public:
	virtual void Open() {}
	/** Leaving the page. Save here. */
	virtual void Close() {}

protected:
	/** Standard frame: title, optional subtitle, content. */
	UWidget* MakePage(const FText& Title, const FText& Subtitle, UWidget* Content);
	UTextBlock* MakeSection(const FText& Text) { return MakeText(Text, ETacFont::Label, 9.f, TacStyle::TextDim); }
	UEditableTextBox* MakeField(const FText& Hint, float Width, bool bPassword = false);
};

/** Choosing how to play: against bots, hosting a lobby, joining one, practising. */
UCLASS()
class FPSGAMEUI_API UTacPlayPage : public UTacMenuPage
{
	GENERATED_BODY()

public:
	virtual void Open() override;
	/** Shown below the join button, e.g. why a server refused. */
	void ShowMessage(const FText& Message);

protected:
	virtual UWidget* Build() override;

private:
	enum class EMode : uint8 { Competitive, Casual, Practice };

	void SelectMode(EMode NewMode);
	void Start();
	void Join();
	UWidget* BuildMatchColumn();
	UWidget* BuildNetworkColumn();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTacButton>> ModeButtons;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ModeText;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> MatchOptions;

	UPROPERTY(Transient)
	TObjectPtr<UTacChoice> Skill;

	UPROPERTY(Transient)
	TObjectPtr<UTacChoice> Bots;

	UPROPERTY(Transient)
	TObjectPtr<UTacChoice> Host;

	UPROPERTY(Transient)
	TObjectPtr<UEditableTextBox> LobbyPassword;

	UPROPERTY(Transient)
	TObjectPtr<UEditableTextBox> Address;

	UPROPERTY(Transient)
	TObjectPtr<UEditableTextBox> JoinPassword;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> JoinMessage;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ServiceMessage;

	UPROPERTY(Transient)
	TObjectPtr<UTacButton> RankedButton;

	UPROPERTY(Transient)
	TObjectPtr<UTacButton> CasualButton;

	EMode Mode = EMode::Competitive;
};

/** Editing the three saved loadouts of the supply menu. */
UCLASS()
class FPSGAMEUI_API UTacLoadoutPage : public UTacMenuPage
{
	GENERATED_BODY()

public:
	virtual void Open() override;
	virtual void Close() override;

protected:
	virtual UWidget* Build() override;

private:
	void SelectPreset(int32 Index);
	void Refresh();
	void AddItem(FName Item);
	void RemoveItem(int32 Position);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTacButton>> PresetButtons;

	UPROPERTY(Transient)
	TObjectPtr<UEditableTextBox> NameField;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Chosen;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Available;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Total;

	int32 Current = 0;
};

/** Name, local career and recent matches. */
UCLASS()
class FPSGAMEUI_API UTacProfilePage : public UTacMenuPage
{
	GENERATED_BODY()

public:
	virtual void Open() override;
	virtual void Close() override;

protected:
	virtual UWidget* Build() override;

private:
	void AddFact(UHorizontalBox* Row, const FText& Label, const FText& Value);
	UWidget* MakeHistoryRow(const FTacMatchRecord& Record);
	void ListReplays();

	UPROPERTY(Transient)
	TObjectPtr<UEditableTextBox> NameField;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Career;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> History;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Replays;
};

/** The two sides and what they want. */
UCLASS()
class FPSGAMEUI_API UTacFactionsPage : public UTacMenuPage
{
	GENERATED_BODY()

protected:
	virtual UWidget* Build() override;
};

/** Main menu: navigation on the left, pages on the right, the scene of the menu map behind both. */
UCLASS()
class FPSGAMEUI_API UTacFrontEnd : public UTacWidget
{
	GENERATED_BODY()

public:
	/** Also reachable from the console for screenshots: TacPage 0..5, -1 for none. */
	void ShowPage(int32 Index);

protected:
	virtual UWidget* Build() override;
	virtual void NativeConstruct() override;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTacButton>> Buttons;

	/** Parallel to Buttons. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTacWidget>> Pages;

	UPROPERTY(Transient)
	TObjectPtr<UTacSettingsScreen> Settings;

	int32 Current = INDEX_NONE;
};
