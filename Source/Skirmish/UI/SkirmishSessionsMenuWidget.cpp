#include "SkirmishSessionsMenuWidget.h"
#include "SkirmishSessionEntryWidget.h"
#include "Components/Button.h"
#include "Components/ComboBoxString.h"
#include "Components/EditableTextBox.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Online/SkirmishSessionSubsystem.h"
#include "Core/SkirmishPlayerSettings.h"
#include "Kismet/GameplayStatics.h"

void USkirmishSessionsMenuWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    // NativeOnInitialized runs once, so nothing is bound twice when the menu is shown again
    if (GameTypeBox)
    {
        GameTypeBox->ClearOptions();
        GameTypeBox->AddOption(TEXT("All vs All"));
        GameTypeBox->AddOption(TEXT("Team"));
        GameTypeBox->SetSelectedIndex(0);
    }

    if (CameraModeBox)
    {
        CameraModeBox->ClearOptions();
        CameraModeBox->AddOption(TEXT("Third Person"));
        CameraModeBox->AddOption(TEXT("First Person"));
        CameraModeBox->SetSelectedIndex(0);
        CameraModeBox->OnSelectionChanged.AddDynamic(this, &USkirmishSessionsMenuWidget::HandleCameraModeChanged);
    }

    if (LoginButton)
    {
        LoginButton->OnClicked.AddDynamic(this, &USkirmishSessionsMenuWidget::HandleLoginClicked);
    }

    if (HostButton)
    {
        HostButton->OnClicked.AddDynamic(this, &USkirmishSessionsMenuWidget::HandleHostClicked);
    }

    if (QuickMatchButton)
    {
        QuickMatchButton->OnClicked.AddDynamic(this, &USkirmishSessionsMenuWidget::HandleQuickMatchClicked);
    }

    if (FindGamesButton)
    {
        FindGamesButton->OnClicked.AddDynamic(this, &USkirmishSessionsMenuWidget::HandleFindGamesClicked);
    }

    if (FindServersButton)
    {
        FindServersButton->OnClicked.AddDynamic(this, &USkirmishSessionsMenuWidget::HandleFindServersClicked);
    }

    if (BackButton)
    {
        BackButton->OnClicked.AddDynamic(this, &USkirmishSessionsMenuWidget::HandleBackClicked);
    }

    if (MatchTypeBox)
    {
        MatchTypeBox->ClearOptions();
        MatchTypeBox->AddOption(TEXT("Players"));
        MatchTypeBox->AddOption(TEXT("Players + Bots"));
        MatchTypeBox->AddOption(TEXT("Bots Only"));
        MatchTypeBox->SetSelectedIndex(0);
    }

    if (BotCountBox)
    {
        BotCountBox->ClearOptions();

        // Up to 11 : with you, that fills a 12 player match
        for (int32 Count = 1; Count <= 11; Count++)
        {
            BotCountBox->AddOption(FString::FromInt(Count));
        }

        BotCountBox->SetSelectedIndex(5);
    }

    if (BotDifficultyBox)
    {
        BotDifficultyBox->ClearOptions();
        BotDifficultyBox->AddOption(TEXT("Easy"));
        BotDifficultyBox->AddOption(TEXT("Normal"));
        BotDifficultyBox->AddOption(TEXT("Hard"));
        BotDifficultyBox->AddOption(TEXT("Insane"));
        BotDifficultyBox->SetSelectedIndex(1);
    }

    if (PlayOfflineButton)
    {
        PlayOfflineButton->OnClicked.AddDynamic(this, &USkirmishSessionsMenuWidget::HandlePlayOfflineClicked);
    }
}

void USkirmishSessionsMenuWidget::NativeConstruct()
{
    Super::NativeConstruct();

    USkirmishSessionSubsystem* SkirmishSession = GetSkirmishSession();

    if (!SkirmishSession)
    {
        return;
    }

    SkirmishSession->OnLoginComplete.AddDynamic(this, &USkirmishSessionsMenuWidget::HandleLoginComplete);
    SkirmishSession->OnSessionsFound.AddDynamic(this, &USkirmishSessionsMenuWidget::HandleSessionsFound);
    SkirmishSession->OnHostComplete.AddDynamic(this, &USkirmishSessionsMenuWidget::HandleHostComplete);
    SkirmishSession->OnJoinComplete.AddDynamic(this, &USkirmishSessionsMenuWidget::HandleJoinComplete);

    // Already logged in from an earlier visit to the menu
    if (SkirmishSession->IsLoggedIn())
    {
        HandleLoginComplete(true, SkirmishSession->GetPlayerName());
    }
    else
    {
        SetStatus(TEXT("Log in to play"));
    }
}

void USkirmishSessionsMenuWidget::NativeDestruct()
{
    USkirmishSessionSubsystem* SkirmishSession = GetSkirmishSession();

    if (SkirmishSession)
    {
        SkirmishSession->OnLoginComplete.RemoveDynamic(this, &USkirmishSessionsMenuWidget::HandleLoginComplete);
        SkirmishSession->OnSessionsFound.RemoveDynamic(this, &USkirmishSessionsMenuWidget::HandleSessionsFound);
        SkirmishSession->OnHostComplete.RemoveDynamic(this, &USkirmishSessionsMenuWidget::HandleHostComplete);
        SkirmishSession->OnJoinComplete.RemoveDynamic(this, &USkirmishSessionsMenuWidget::HandleJoinComplete);
    }

    Super::NativeDestruct();
}

USkirmishSessionSubsystem* USkirmishSessionsMenuWidget::GetSkirmishSession() const
{
    UGameInstance* GameInstance = GetGameInstance();

    if (!GameInstance)
    {
        return nullptr;
    }

    return GameInstance->GetSubsystem<USkirmishSessionSubsystem>();
}

ESkirmishGameType USkirmishSessionsMenuWidget::GetSelectedGameType() const
{
    if (GameTypeBox && GameTypeBox->GetSelectedIndex() == 1)
    {
        return ESkirmishGameType::Team;
    }

    return ESkirmishGameType::AllVsAll;
}

void USkirmishSessionsMenuWidget::SetStatus(const FString& Message)
{
    if (StatusText)
    {
        StatusText->SetText(FText::FromString(Message));
    }
}

void USkirmishSessionsMenuWidget::HandleLoginClicked()
{
    USkirmishSessionSubsystem* SkirmishSession = GetSkirmishSession();

    if (!SkirmishSession)
    {
        return;
    }

    // Empty : the Epic account page. A name : the Developer Authentication Tool
    const FString CredentialName = CredentialBox ? CredentialBox->GetText().ToString() : FString();

    SetStatus(TEXT("Logging in..."));
    SkirmishSession->Login(CredentialName);
}

void USkirmishSessionsMenuWidget::HandleHostClicked()
{
    USkirmishSessionSubsystem* SkirmishSession = GetSkirmishSession();

    if (SkirmishSession)
    {
        StoreBotOptions();
        SetStatus(TEXT("Hosting..."));
        SkirmishSession->HostGame(GetSelectedGameType());
    }
}

void USkirmishSessionsMenuWidget::HandleQuickMatchClicked()
{
    USkirmishSessionSubsystem* SkirmishSession = GetSkirmishSession();

    if (SkirmishSession)
    {
        StoreBotOptions();
        SetStatus(TEXT("Looking for a game..."));
        SkirmishSession->QuickMatch(GetSelectedGameType());
    }
}

void USkirmishSessionsMenuWidget::HandleFindGamesClicked()
{
    USkirmishSessionSubsystem* SkirmishSession = GetSkirmishSession();

    if (SkirmishSession)
    {
        SetStatus(TEXT("Searching..."));
        SkirmishSession->FindGames();
    }
}

void USkirmishSessionsMenuWidget::HandleFindServersClicked()
{
    USkirmishSessionSubsystem* SkirmishSession = GetSkirmishSession();

    if (SkirmishSession)
    {
        SetStatus(TEXT("Searching for servers..."));
        SkirmishSession->FindServers();
    }
}

void USkirmishSessionsMenuWidget::HandleBackClicked()
{
    // The HUD owns both menus, so it decides what to show
    OnBackRequested.Broadcast();
}

void USkirmishSessionsMenuWidget::HandleCameraModeChanged(FString SelectedItem, ESelectInfo::Type SelectionType)
{
    UGameInstance* GameInstance = GetGameInstance();
    USkirmishPlayerSettings* SkirmishPlayerSettings = GameInstance ? GameInstance->GetSubsystem<USkirmishPlayerSettings>() : nullptr;

    if (!SkirmishPlayerSettings || !CameraModeBox)
    {
        return;
    }

    const bool bFirstPerson = CameraModeBox->GetSelectedIndex() == 1;
    SkirmishPlayerSettings->SetStartCameraMode(bFirstPerson ? ESkirmishCameraMode::FirstPerson : ESkirmishCameraMode::ThirdPerson);
}

void USkirmishSessionsMenuWidget::HandleLoginComplete(bool bWasSuccessful, const FString& PlayerName)
{
    if (PlayerNameText)
    {
        PlayerNameText->SetText(FText::FromString(bWasSuccessful ? PlayerName : TEXT("Not logged in")));
    }

    SetStatus(bWasSuccessful ? TEXT("Ready to play") : TEXT("Login failed"));
}

void USkirmishSessionsMenuWidget::HandleSessionsFound(const TArray<FSkirmishSessionResult>& Results)
{
    if (!SessionList)
    {
        return;
    }

    SessionList->ClearChildren();

    for (const FSkirmishSessionResult& Result : Results)
    {
        USkirmishSessionEntryWidget* SessionEntry = CreateWidget<USkirmishSessionEntryWidget>(this, SessionEntryClass);

        if (SessionEntry)
        {
            SessionEntry->Setup(Result);
            SessionList->AddChild(SessionEntry);
        }
    }

    SetStatus(FString::Printf(TEXT("Found %d game(s)"), Results.Num()));
}

void USkirmishSessionsMenuWidget::HandleHostComplete(bool bWasSuccessful)
{
    SetStatus(bWasSuccessful ? TEXT("Opening the lobby...") : TEXT("Could not host"));
}

void USkirmishSessionsMenuWidget::HandleJoinComplete(bool bWasSuccessful)
{
    SetStatus(bWasSuccessful ? TEXT("Joining...") : TEXT("Could not join"));
}

int32 USkirmishSessionsMenuWidget::GetSelectedBotCount() const
{
    // Players only : no bots at all
    if (!MatchTypeBox || MatchTypeBox->GetSelectedIndex() == 0 || !BotCountBox)
    {
        return 0;
    }

    return BotCountBox->GetSelectedIndex() + 1;
}

int32 USkirmishSessionsMenuWidget::GetSelectedBotDifficulty() const
{
    return BotDifficultyBox ? FMath::Max(BotDifficultyBox->GetSelectedIndex(), 0) : 1;
}

bool USkirmishSessionsMenuWidget::IsBotsOnlySelected() const
{
    return MatchTypeBox && MatchTypeBox->GetSelectedIndex() == 2;
}

void USkirmishSessionsMenuWidget::StoreBotOptions()
{
    USkirmishSessionSubsystem* SkirmishSession = GetSkirmishSession();

    if (SkirmishSession)
    {
        SkirmishSession->SetBotOptions(GetSelectedBotCount(), GetSelectedBotDifficulty(), IsBotsOnlySelected());
    }
}

void USkirmishSessionsMenuWidget::HandlePlayOfflineClicked()
{
    // Not set in Class Defaults : opening "None" falls back to the default map (the main menu)
    if (OfflineMap.IsNull())
    {
        SetStatus(TEXT("Set Offline Map in the menu's Class Defaults"));
        return;
    }

    const FString Options = FString::Printf(TEXT("GameType=%d?Bots=%d?BotDifficulty=%d?BotsOnly=%d"),
        static_cast<int32>(GetSelectedGameType()), GetSelectedBotCount(), GetSelectedBotDifficulty(), IsBotsOnlySelected() ? 1 : 0);

    // No login and no session : the match runs on this PC only, with no network at all
    UGameplayStatics::OpenLevelBySoftObjectPtr(this, OfflineMap, true, Options);
}
