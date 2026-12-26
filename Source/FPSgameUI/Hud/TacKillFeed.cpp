#include "Hud/TacKillFeed.h"

#include "Data/TacItemDefinition.h"
#include "Engine/World.h"
#include "Match/TacGameState.h"
#include "Match/TacPlayerState.h"

namespace
{
	constexpr int32 MaxEntries = 6;
	constexpr double EntryTime = 6.0;
	constexpr double OwnEntryTime = 9.0;
	constexpr double FadeTime = 0.5;
}

UWidget* UTacKillFeed::Build()
{
	Rows = Make<UVerticalBox>();
	return Rows;
}

void UTacKillFeed::Push(const FTacKillEvent& Event)
{
	if (!Event.Victim)
	{
		return;
	}
	const ATacPlayerState* Self = GetMatchPlayer();
	const bool bOwn = Self && (Event.Killer == Self || Event.Victim == Self || Event.Assister == Self);
	const auto MakeName = [this](const ATacPlayerState* Player, bool bStrong)
	{
		return MakeText(FText::FromString(Player->GetPlayerName()), bStrong ? ETacFont::Strong : ETacFont::Body, 11.5f, TacStyle::GetSideColor(Player->GetSide()));
	};

	UHorizontalBox* Row = Make<UHorizontalBox>();
	const bool bSelfInflicted = !Event.Killer || Event.Killer == Event.Victim;
	if (!bSelfInflicted)
	{
		Add(Row, MakeName(Event.Killer, true));
		if (Event.Assister && Event.Assister != Event.Killer)
		{
			Add(Row, MakeText(INVTEXT("+"), ETacFont::Body, 11.f, TacStyle::TextDim), FMargin(5.f, 0.f));
			Add(Row, MakeName(Event.Assister, false));
		}
	}

	UImage* Weapon = MakeItemIcon(17.f);
	SetItemIcon(*Weapon, Event.Item, 17.f);
	Add(Row, Weapon, FMargin(bSelfInflicted ? 0.f : 10.f, 0.f, 0.f, 0.f));
	if (!Event.Item)
	{
		Add(Row, MakeGlyph(ETacGlyph::Skull, 16.f), FMargin(bSelfInflicted ? 0.f : 10.f, 0.f, 0.f, 0.f));
	}
	const TPair<bool, ETacGlyph> Marks[] = {
		{ Event.bHeadshot, ETacGlyph::Headshot }, { Event.bThroughWall, ETacGlyph::Wall }, { Event.bThroughSmoke, ETacGlyph::Smoke } };
	for (const TPair<bool, ETacGlyph>& Mark : Marks)
	{
		if (Mark.Key)
		{
			Add(Row, MakeGlyph(Mark.Value, 16.f, Mark.Value == ETacGlyph::Headshot ? TacStyle::Amber : TacStyle::Text), FMargin(6.f, 0.f, 0.f, 0.f));
		}
	}
	Add(Row, MakeName(Event.Victim, true), FMargin(10.f, 0.f, 0.f, 0.f));

	UHorizontalBox* Framed = Make<UHorizontalBox>();
	Add(Framed, MakeRule(3.f, 24.f, bOwn ? TacStyle::Accent : FLinearColor::Transparent), FMargin(), VAlign_Fill);
	Add(Framed, MakePlate(Row, bOwn ? TacStyle::PlateSolid : TacStyle::Plate, FMargin(9.f, 3.f, 11.f, 4.f)));
	Add(Rows, Framed, FMargin(0.f, 0.f, 0.f, 3.f), HAlign_Left);

	FEntry& Entry = Entries.AddDefaulted_GetRef();
	Entry.Row = Framed;
	Entry.Expires = GetWorld()->GetRealTimeSeconds() + (bOwn ? OwnEntryTime : EntryTime);
	if (Entries.Num() > MaxEntries)
	{
		Entries[0].Expires = 0.0;
	}
}

void UTacKillFeed::Clear()
{
	Entries.Reset();
	Rows->ClearChildren();
}

void UTacKillFeed::Refresh(const FTacHudContext& Context, float DeltaSeconds)
{
	const double Now = GetWorld()->GetRealTimeSeconds();
	for (int32 Index = Entries.Num() - 1; Index >= 0; --Index)
	{
		UWidget* Row = Entries[Index].Row.Get();
		const double Left = Entries[Index].Expires - Now;
		if (!Row || Left <= 0.0)
		{
			if (Row)
			{
				Row->RemoveFromParent();
			}
			Entries.RemoveAt(Index);
		}
		else if (Left < FadeTime)
		{
			Row->SetRenderOpacity(static_cast<float>(Left / FadeTime));
		}
	}
}
