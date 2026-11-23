#include "SkirmishSessionsMenuWidget.h"
#include "SkirmishSessionEntryWidget.h"
#include "Components/Button.h"
#include "Components/ComboBoxString.h"
#include "Components/EditableTextBox.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Online/SkirmishSessionSubsystem.h"
#include "Core/SkirmishPlayerSettings.h"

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
        SetStatus(TEXT("Hosting..."));
        SkirmishSession->HostGame(GetSelectedGameType());
    }
}

void USkirmishSessionsMenuWidget::HandleQuickMatchClicked()
{
    USkirmishSessionSubsystem* SkirmishSession = GetSkirmishSession();

    if (SkirmishSession)
    {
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
