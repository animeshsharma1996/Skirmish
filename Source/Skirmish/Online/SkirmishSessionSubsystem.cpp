#include "SkirmishSessionSubsystem.h"
#include "OnlineSubsystem.h"
#include "Engine/Engine.h"
#include "OnlineSessionSettings.h"
#include "Online/OnlineSessionNames.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/GameSession.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "HAL/PlatformProcess.h"

namespace
{
    const FName SkirmishGameTypeKey(TEXT("SKIRMISHGAMETYPE"));
    const FName BucketIdKey(TEXT("OSSEOS_BUCKET_ID_ATTRIBUTE_KEY"));
    const FString SkirmishBucketId(TEXT("Skirmish"));

    /** Reads the advertised game type from a search result, or INDEX_NONE if it is missing */
    int32 GetGameTypeValue(const FOnlineSessionSearchResult& SearchResult)
    {
        const FOnlineSessionSetting* Setting = SearchResult.Session.SessionSettings.Settings.Find(SkirmishGameTypeKey);

        if (!Setting)
        {
            return INDEX_NONE;
        }

        // EOS sends every number back as int64, other subsystems keep int32
        if (Setting->Data.GetType() == EOnlineKeyValuePairDataType::Int64)
        {
            int64 Value = 0;
            Setting->Data.GetValue(Value);

            return static_cast<int32>(Value);
        }

        int32 Value = INDEX_NONE;
        Setting->Data.GetValue(Value);

        return Value;
    }

    int32 GetOpenSlots(const FOnlineSessionSearchResult& SearchResult)
    {
        return FMath::Max(SearchResult.Session.NumOpenPublicConnections, SearchResult.Session.NumOpenPrivateConnections);
    }
}

void USkirmishSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Before anything asks for the online subsystem or makes a net driver
    SelectPlatform();

    IOnlineSessionPtr SessionInterface = GetSessionInterface();

    if (SessionInterface.IsValid())
    {
        // Steam : "Join Game" on a friend in the overlay arrives as an accepted invite
        InviteAcceptedHandle = SessionInterface->AddOnSessionUserInviteAcceptedDelegate_Handle(
            FOnSessionUserInviteAcceptedDelegate::CreateUObject(this, &USkirmishSessionSubsystem::HandleInviteAccepted));
    }
}

void USkirmishSessionSubsystem::Deinitialize()
{
    IOnlineSessionPtr SessionInterface = GetSessionInterface();

    if (SessionInterface.IsValid())
    {
        SessionInterface->ClearOnSessionUserInviteAcceptedDelegate_Handle(InviteAcceptedHandle);
    }

    Super::Deinitialize();
}

void USkirmishSessionSubsystem::HandleInviteAccepted(const bool bWasSuccessful, const int32 ControllerId, FUniqueNetIdPtr UserId, const FOnlineSessionSearchResult& InviteResult)
{
    if (!bWasSuccessful || !InviteResult.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("Invite : the game could not be found"));
        return;
    }

    UE_LOG(LogTemp, Warning, TEXT("Invite : joining %s"), *InviteResult.Session.OwningUserName);
    JoinSearchResult(InviteResult);
}

void USkirmishSessionSubsystem::SelectPlatform()
{
    FString Platform;

    // A command line choice always wins : -SkirmishPlatform=EOS or -SkirmishPlatform=Steam
    if (!FParse::Value(FCommandLine::Get(), TEXT("SkirmishPlatform="), Platform))
    {
        // Steam needs its client running. The editor (PIE) and dedicated servers always use EOS,
        // so two PIE windows can still log in as two different players
        const bool bSteamRunning = FPlatformProcess::IsApplicationRunning(TEXT("steam.exe")) || FPlatformProcess::IsApplicationRunning(TEXT("steam"));
        const bool bCanUseSteam = !GIsEditor && !IsRunningDedicatedServer() && bSteamRunning;

        Platform = bCanUseSteam ? TEXT("Steam") : TEXT("EOS");
    }

    FString CurrentPlatform;
    GConfig->GetString(TEXT("OnlineSubsystem"), TEXT("DefaultPlatformService"), CurrentPlatform, GEngineIni);

    if (!CurrentPlatform.Equals(Platform, ESearchCase::IgnoreCase))
    {
        // The engine reads the default platform from config, so change it there and reload it
        GConfig->SetString(TEXT("OnlineSubsystem"), TEXT("DefaultPlatformService"), *Platform, GEngineIni);
        IOnlineSubsystem::ReloadDefaultSubsystem();

        // Steam would not start (for example, not logged in) : fall back to EOS
        if (!IOnlineSubsystem::Get())
        {
            Platform = TEXT("EOS");
            GConfig->SetString(TEXT("OnlineSubsystem"), TEXT("DefaultPlatformService"), *Platform, GEngineIni);
            IOnlineSubsystem::ReloadDefaultSubsystem();
        }
    }

    ApplyNetDriver(Platform);

    UE_LOG(LogTemp, Warning, TEXT("Online platform : %s"), *GetPlatformName());
}

void USkirmishSessionSubsystem::ApplyNetDriver(const FString& Platform)
{
    // The editor has its own net drivers (plain IP) for PIE : leave them alone
    if (!GEngine || GIsEditor)
    {
        return;
    }

    // Steam's net driver joins Steam lobbies and still connects to plain IP addresses (hosted servers).
    // EOS's net driver does the same for EOS lobbies
    const bool bSteam = Platform.Equals(TEXT("Steam"), ESearchCase::IgnoreCase);
    const FName DriverClassName = bSteam ? FName(TEXT("/Script/SocketSubsystemSteamIP.SteamNetDriver")) : FName(TEXT("/Script/SocketSubsystemEOS.NetDriverEOS"));

    for (FNetDriverDefinition& Definition : GEngine->NetDriverDefinitions)
    {
        if (Definition.DefName == NAME_GameNetDriver)
        {
            Definition.DriverClassName = DriverClassName;
            Definition.DriverClassNameFallback = FName(TEXT("/Script/OnlineSubsystemUtils.IpNetDriver"));
        }
    }
}

FString USkirmishSessionSubsystem::GetPlatformName() const
{
    IOnlineSubsystem* OnlineSubsystem = IOnlineSubsystem::Get();

    if (!OnlineSubsystem)
    {
        return TEXT("None");
    }

    return OnlineSubsystem->GetSubsystemName().ToString();
}

void USkirmishSessionSubsystem::ApplyPlayerName()
{
    UGameInstance* GameInstance = GetGameInstance();
    APlayerController* PlayerController = GameInstance ? GameInstance->GetFirstLocalPlayerController() : nullptr;

    if (PlayerController)
    {
        PlayerController->SetName(GetPlayerName());
    }
}

IOnlineIdentityPtr USkirmishSessionSubsystem::GetIdentityInterface() const
{
    IOnlineSubsystem* OnlineSubsystem = IOnlineSubsystem::Get();

    if (!OnlineSubsystem)
    {
        return nullptr;
    }

    return OnlineSubsystem->GetIdentityInterface();
}

void USkirmishSessionSubsystem::Login(const FString& CredentialName)
{
    IOnlineIdentityPtr IdentityInterface = GetIdentityInterface();

    if (!IdentityInterface.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("No online identity - is an Online Subsystem plugin enabled?"));
        return;
    }

    if (IsLoggedIn())
    {
        // Steam logs in with the Steam client, before the game starts
        ApplyPlayerName();
        OnLoginComplete.Broadcast(true, GetPlayerName());
        return;
    }

    FOnlineAccountCredentials Credentials;

    if (CredentialName.IsEmpty())
    {
        Credentials.Type = TEXT("accountportal");
    }
    else
    {
        Credentials.Type = TEXT("developer");
        Credentials.Id = DevAuthAddress;
        Credentials.Token = CredentialName;
    }

    LoginCompleteHandle = IdentityInterface->AddOnLoginCompleteDelegate_Handle(0, FOnLoginCompleteDelegate::CreateUObject(this, &USkirmishSessionSubsystem::HandleLoginComplete));

    IdentityInterface->Login(0, Credentials);
}

void USkirmishSessionSubsystem::HandleLoginComplete(int32 LocalUserNum, bool bWasSuccessful, const FUniqueNetId& UserId, const FString& Error)
{
    IOnlineIdentityPtr IdentityInterface = GetIdentityInterface();

    if (IdentityInterface.IsValid())
    {
        IdentityInterface->ClearOnLoginCompleteDelegate_Handle(0, LoginCompleteHandle);
    }

    const FString Message = bWasSuccessful
        ? FString::Printf(TEXT("Logged in to %s as %s"), *GetPlatformName(), *GetPlayerName())
        : FString::Printf(TEXT("Login failed : %s"), *Error);

    UE_LOG(LogTemp, Warning, TEXT("%s"), *Message);

    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(-1, 5.f, bWasSuccessful ? FColor::Green : FColor::Red, Message);
    }

    OnLoginComplete.Broadcast(bWasSuccessful, GetPlayerName());

    if (bWasSuccessful)
    {
        ApplyPlayerName();
    }
}

bool USkirmishSessionSubsystem::IsLoggedIn() const
{
    IOnlineIdentityPtr IdentityInterface = GetIdentityInterface();

    return IdentityInterface.IsValid() && IdentityInterface->GetLoginStatus(0) == ELoginStatus::LoggedIn;
}

FString USkirmishSessionSubsystem::GetPlayerName() const
{
    IOnlineIdentityPtr IdentityInterface = GetIdentityInterface();

    if (!IdentityInterface.IsValid())
    {
        return FString();
    }

    return IdentityInterface->GetPlayerNickname(0);
}

IOnlineSessionPtr USkirmishSessionSubsystem::GetSessionInterface() const
{
    IOnlineSubsystem* OnlineSubsystem = IOnlineSubsystem::Get();

    if (!OnlineSubsystem)
    {
        return nullptr;
    }

    return OnlineSubsystem->GetSessionInterface();
}

void USkirmishSessionSubsystem::ClearSessionThen(TFunction<void()> Next)
{
    IOnlineSessionPtr SessionInterface = GetSessionInterface();

    if (!SessionInterface.IsValid() || !SessionInterface->GetNamedSession(NAME_GameSession))
    {
        Next();
        return;
    }

    AfterDestroy = Next;
    DestroySessionHandle = SessionInterface->AddOnDestroySessionCompleteDelegate_Handle(
        FOnDestroySessionCompleteDelegate::CreateUObject(this, &USkirmishSessionSubsystem::HandleDestroySessionComplete));

    if (!SessionInterface->DestroySession(NAME_GameSession))
    {
        SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionHandle);
        AfterDestroy = nullptr;
        Next();
    }
}

void USkirmishSessionSubsystem::HandleDestroySessionComplete(FName SessionName, bool bWasSuccessful)
{
    IOnlineSessionPtr SessionInterface = GetSessionInterface();

    if (SessionInterface.IsValid())
    {
        SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionHandle);
    }

    if (AfterDestroy)
    {
        TFunction<void()> Next = MoveTemp(AfterDestroy);
        AfterDestroy = nullptr;
        Next();
    }
}

void USkirmishSessionSubsystem::HostGame(ESkirmishGameType GameType)
{
    if (!GetSessionInterface().IsValid() || !IsLoggedIn())
    {
        UE_LOG(LogTemp, Error, TEXT("HostGame : log in first"));
        OnHostComplete.Broadcast(false);
        return;
    }

    // One setting for every way of hosting : [/Script/Engine.GameSession] in DefaultGame.ini
    const AGameSession* DefaultGameSession = GetDefault<AGameSession>();
    const int32 MaxPlayers = DefaultGameSession ? DefaultGameSession->MaxPlayers : 12;

    ClearSessionThen([this, GameType, MaxPlayers]()
    {
        IOnlineSessionPtr SessionInterface = GetSessionInterface();

        if (!SessionInterface.IsValid())
        {
            OnHostComplete.Broadcast(false);
            return;
        }

        FOnlineSessionSettings Settings;
        Settings.NumPublicConnections = MaxPlayers;
        Settings.bShouldAdvertise = true;      // Can be found by searches
        Settings.bUsesPresence = true;         // Linked to the player's online presence
        Settings.bUseLobbiesIfAvailable = true; // EOS lobbies
        Settings.bAllowJoinInProgress = true;
        Settings.bAllowJoinViaPresence = true;
        Settings.bIsLANMatch = false;
        Settings.Set(SkirmishGameTypeKey, static_cast<int32>(GameType), EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);

        HostedGameType = GameType;

        Settings.Set(BucketIdKey, SkirmishBucketId, EOnlineDataAdvertisementType::ViaOnlineService);

        CreateSessionHandle = SessionInterface->AddOnCreateSessionCompleteDelegate_Handle(
            FOnCreateSessionCompleteDelegate::CreateUObject(this, &USkirmishSessionSubsystem::HandleCreateSessionComplete));

        if (!SessionInterface->CreateSession(0, NAME_GameSession, Settings))
        {
            SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionHandle);
            OnHostComplete.Broadcast(false);
        }
    });
}

void USkirmishSessionSubsystem::HandleCreateSessionComplete(FName SessionName, bool bWasSuccessful)
{
    IOnlineSessionPtr SessionInterface = GetSessionInterface();

    if (SessionInterface.IsValid())
    {
        SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionHandle);
    }

    UE_LOG(LogTemp, Warning, TEXT("Create session : %s"), bWasSuccessful ? TEXT("success") : TEXT("failed"));
    OnHostComplete.Broadcast(bWasSuccessful);

    if (IsRunningDedicatedServer())
    {
        return;
    }

    if (!bWasSuccessful)
    {
        return;
    }

    UGameInstance* GameInstance = GetGameInstance();
    UWorld* World = GameInstance ? GameInstance->GetWorld() : nullptr;

    if (World)
    {
        UGameplayStatics::OpenLevel(World, FName(*HostMapPath), true, TEXT("listen"));
    }
}

void USkirmishSessionSubsystem::HandleFindSessionsComplete(bool bWasSuccessful)
{
    IOnlineSessionPtr SessionInterface = GetSessionInterface();

    if (SessionInterface.IsValid())
    {
        SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsHandle);
    }

    TArray<FSkirmishSessionResult> Results;

    if (bWasSuccessful && SessionSearch.IsValid())
    {
        for (int32 Index = 0; Index < SessionSearch->SearchResults.Num(); ++Index)
        {
            const FOnlineSessionSearchResult& SearchResult = SessionSearch->SearchResults[Index];

            FSkirmishSessionResult SessionResult;
            SessionResult.Index = Index;
            SessionResult.HostName = SearchResult.Session.SessionSettings.bIsDedicated ? TEXT("Dedicated Server") : SearchResult.Session.OwningUserName;
            SessionResult.MaxPlayers = SearchResult.Session.SessionSettings.NumPublicConnections;
            SessionResult.CurrentPlayers = SessionResult.MaxPlayers - GetOpenSlots(SearchResult);
            SessionResult.PingMs = SearchResult.PingInMs;

            const bool bTeam = GetGameTypeValue(SearchResult) == static_cast<int32>(ESkirmishGameType::Team);
            SessionResult.GameType = bTeam ? ESkirmishGameType::Team : ESkirmishGameType::AllVsAll;

            Results.Add(SessionResult);

            const FString Line = FString::Printf(TEXT("[%d] %s  %s  %d/%d"), Index, *SessionResult.HostName,
                SessionResult.GameType == ESkirmishGameType::Team ? TEXT("Team") : TEXT("All vs All"),
                SessionResult.CurrentPlayers, SessionResult.MaxPlayers);

            UE_LOG(LogTemp, Warning, TEXT("%s"), *Line);

            if (GEngine)
            {
                GEngine->AddOnScreenDebugMessage(-1, 10.f, FColor::Cyan, Line);
            }
        }
    }

    UE_LOG(LogTemp, Warning, TEXT("Found %d game(s)"), Results.Num());
    OnSessionsFound.Broadcast(Results);

    if (bQuickMatchPending)
    {
        FinishQuickMatch();
    }
}

void USkirmishSessionSubsystem::JoinGame(int32 Index)
{
    if (!SessionSearch.IsValid() || !SessionSearch->SearchResults.IsValidIndex(Index))
    {
        UE_LOG(LogTemp, Error, TEXT("JoinGame : no search result %d"), Index);
        OnJoinComplete.Broadcast(false);
        return;
    }

    JoinSearchResult(SessionSearch->SearchResults[Index]);
}

void USkirmishSessionSubsystem::JoinSearchResult(const FOnlineSessionSearchResult& SearchResult)
{
    // A copy : a new search could replace the list while the old session is being destroyed
    ClearSessionThen([this, SearchResult]()
    {
        IOnlineSessionPtr SessionInterface = GetSessionInterface();

        if (!SessionInterface.IsValid())
        {
            OnJoinComplete.Broadcast(false);
            return;
        }

        JoinSessionHandle = SessionInterface->AddOnJoinSessionCompleteDelegate_Handle(
            FOnJoinSessionCompleteDelegate::CreateUObject(this, &USkirmishSessionSubsystem::HandleJoinSessionComplete));

        if (!SessionInterface->JoinSession(0, NAME_GameSession, SearchResult))
        {
            SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionHandle);
            OnJoinComplete.Broadcast(false);
        }
    });
}

void USkirmishSessionSubsystem::HandleJoinSessionComplete(FName SessionName, EOnJoinSessionCompleteResult::Type Result)
{
    IOnlineSessionPtr SessionInterface = GetSessionInterface();

    if (!SessionInterface.IsValid())
    {
        OnJoinComplete.Broadcast(false);
        return;
    }

    SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionHandle);

    FString Address;
    const bool bJoined = Result == EOnJoinSessionCompleteResult::Success
        && SessionInterface->GetResolvedConnectString(NAME_GameSession, Address);

    UE_LOG(LogTemp, Warning, TEXT("Join session : %s %s"), bJoined ? TEXT("success") : TEXT("failed"), *Address);
    OnJoinComplete.Broadcast(bJoined);

    if (!bJoined)
    {
        return;
    }

    UGameInstance* GameInstance = GetGameInstance();
    APlayerController* PlayerController = GameInstance ? GameInstance->GetFirstLocalPlayerController() : nullptr;

    if (PlayerController)
    {
        PlayerController->ClientTravel(Address, ETravelType::TRAVEL_Absolute);
    }
}

void USkirmishSessionSubsystem::FindGames()
{
    bQuickMatchPending = false;
    StartSearch(false, ESkirmishGameType::AllVsAll);
}

void USkirmishSessionSubsystem::FindServers()
{
    bQuickMatchPending = false;
    StartSearch(false, ESkirmishGameType::AllVsAll, true);
}

void USkirmishSessionSubsystem::StartSearch(bool bFilterGameType, ESkirmishGameType GameType, bool bDedicatedServers)
{
    IOnlineSessionPtr SessionInterface = GetSessionInterface();

    if (!SessionInterface.IsValid() || !IsLoggedIn())
    {
        UE_LOG(LogTemp, Error, TEXT("Search : log in first"));
        bQuickMatchPending = false;
        OnSessionsFound.Broadcast(TArray<FSkirmishSessionResult>());
        return;
    }

    SessionSearch = MakeShared<FOnlineSessionSearch>();
    SessionSearch->MaxSearchResults = 20;
    SessionSearch->bIsLanQuery = false;
    SessionSearch->QuerySettings.Set(SEARCH_LOBBIES, !bDedicatedServers, EOnlineComparisonOp::Equals);
    SessionSearch->QuerySettings.Set(BucketIdKey, SkirmishBucketId, EOnlineComparisonOp::Equals);

    if (bFilterGameType)
    {
        SessionSearch->QuerySettings.Set(SkirmishGameTypeKey, static_cast<int32>(GameType), EOnlineComparisonOp::Equals);
    }

    FindSessionsHandle = SessionInterface->AddOnFindSessionsCompleteDelegate_Handle(FOnFindSessionsCompleteDelegate::CreateUObject(this, &USkirmishSessionSubsystem::HandleFindSessionsComplete));

    if (!SessionInterface->FindSessions(0, SessionSearch.ToSharedRef()))
    {
        SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsHandle);
        bQuickMatchPending = false;
        OnSessionsFound.Broadcast(TArray<FSkirmishSessionResult>());
    }
}

void USkirmishSessionSubsystem::QuickMatch(ESkirmishGameType GameType)
{
    bQuickMatchPending = true;
    bQuickMatchServers = true; // Dedicated servers first
    QuickMatchGameType = GameType;
    StartSearch(true, GameType, true);
}

void USkirmishSessionSubsystem::FinishQuickMatch()
{
    bQuickMatchPending = false;

    if (SessionSearch.IsValid())
    {
        for (int32 Index = 0; Index < SessionSearch->SearchResults.Num(); ++Index)
        {
            const FOnlineSessionSearchResult& SearchResult = SessionSearch->SearchResults[Index];

            const int32 GameTypeValue = GetGameTypeValue(SearchResult);

            if (GetOpenSlots(SearchResult) > 0 && GameTypeValue == static_cast<int32>(QuickMatchGameType))
            {
                UE_LOG(LogTemp, Warning, TEXT("Quick Match : joining %s"), *SearchResult.Session.OwningUserName);
                JoinGame(Index);
                return;
            }
        }
    }

    // No free dedicated server - try player-hosted games next
    if (bQuickMatchServers)
    {
        bQuickMatchServers = false;
        bQuickMatchPending = true;
        StartSearch(true, QuickMatchGameType, false);
        return;
    }

    UE_LOG(LogTemp, Warning, TEXT("Quick Match : no game found - hosting one"));
    HostGame(QuickMatchGameType);
}

void USkirmishSessionSubsystem::LeaveGame()
{
    ClearSessionThen([this]()
    {
        UGameInstance* GameInstance = GetGameInstance();

        if (GameInstance)
        {
            GameInstance->ReturnToMainMenu();
        }
    });
}

void USkirmishSessionSubsystem::RegisterDedicatedServer(ESkirmishGameType GameType, int32 MaxPlayers)
{
    IOnlineSessionPtr SessionInterface = GetSessionInterface();

    if (!IsRunningDedicatedServer() || !SessionInterface.IsValid())
    {
        return;
    }

    if (SessionInterface->GetNamedSession(NAME_GameSession))
    {
        return;
    }

    FOnlineSessionSettings Settings;
    Settings.NumPublicConnections = MaxPlayers;
    Settings.bIsDedicated = true;
    Settings.bShouldAdvertise = true;
    Settings.bUsesPresence = false;          
    Settings.bUseLobbiesIfAvailable = false; 
    Settings.bAllowJoinInProgress = true;
    Settings.bIsLANMatch = false;
    Settings.Set(SkirmishGameTypeKey, static_cast<int32>(GameType), EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
    Settings.Set(BucketIdKey, SkirmishBucketId, EOnlineDataAdvertisementType::ViaOnlineService);

    HostedGameType = GameType;

    CreateSessionHandle = SessionInterface->AddOnCreateSessionCompleteDelegate_Handle(FOnCreateSessionCompleteDelegate::CreateUObject(this, &USkirmishSessionSubsystem::HandleCreateSessionComplete));

    if (!SessionInterface->CreateSession(0, NAME_GameSession, Settings))
    {
        SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionHandle);
        UE_LOG(LogTemp, Error, TEXT("RegisterDedicatedServer : CreateSession failed"));
    }
}

void USkirmishSessionSubsystem::SetBotOptions(int32 NewBotCount, int32 NewBotDifficulty, bool bNewBotsOnly)
{
    BotCount = NewBotCount;
    BotDifficulty = NewBotDifficulty;
    bBotsOnly = bNewBotsOnly;
}

FString USkirmishSessionSubsystem::GetBotOptions() const
{
    return FString::Printf(TEXT("?Bots=%d?BotDifficulty=%d?BotsOnly=%d"), BotCount, BotDifficulty, bBotsOnly ? 1 : 0);
}
