#include "Match/TacTravel.h"

#include "FPSgame.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Settings/TacProjectSettings.h"

FString TacTravel::Sanitize(const FString& Input)
{
	FString Clean;
	for (const TCHAR Letter : Input.TrimStartAndEnd())
	{
		if (FChar::IsAlnum(Letter) || Letter == TEXT('.') || Letter == TEXT(':') || Letter == TEXT('-') || Letter == TEXT('_'))
		{
			Clean.AppendChar(Letter);
		}
	}
	return Clean.Left(64);
}

FString FTacMatchSetup::ToOptions() const
{
	TArray<FString> Options;
	if (bHost)
	{
		Options.Add(TEXT("listen"));
	}
	Options.Add(FString::Printf(TEXT("Bots=%d"), FMath::Max(0, BotsPerTeam)));
	Options.Add(FString::Printf(TEXT("BotSkill=%d"), FMath::Clamp(BotSkill, 0, 2)));
	if (const FString Clean = TacTravel::Sanitize(Rules); !Clean.IsEmpty())
	{
		Options.Add(TEXT("Rules=") + Clean);
	}
	if (const FString Clean = TacTravel::Sanitize(Password); bHost && !Clean.IsEmpty())
	{
		Options.Add(TEXT("Password=") + Clean);
	}
	if (bRecord)
	{
		Options.Add(TEXT("Record=1"));
	}
	return FString::Join(Options, TEXT("?"));
}

void TacTravel::ToMenu(const UObject* Context)
{
	UGameplayStatics::OpenLevel(Context, FName(UTacProjectSettings::Get().MenuMap.GetLongPackageName()), true);
}

void TacTravel::StartMatch(const UObject* Context, const FTacMatchSetup& Setup)
{
	const FString Options = Setup.ToOptions();
	UE_LOG(LogTac, Log, TEXT("Opening %s?%s"), *Setup.Map.GetLongPackageName(), *Options);
	UGameplayStatics::OpenLevel(Context, FName(Setup.Map.GetLongPackageName()), true, Options);
}

bool TacTravel::Join(APlayerController& Controller, const FString& Address, const FString& Password)
{
	const FString Host = Sanitize(Address);
	if (Host.IsEmpty())
	{
		return false;
	}
	const FString Key = Sanitize(Password);
	Controller.ClientTravel(Key.IsEmpty() ? Host : Host + TEXT("?Password=") + Key, TRAVEL_Absolute);
	return true;
}
