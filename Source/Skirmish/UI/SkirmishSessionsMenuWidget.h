#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Core/SkirmishTypes.h"
#include "Types/SlateEnums.h"
#include "SkirmishSessionsMenuWidget.generated.h"

class UButton;
class UComboBoxString;
class UEditableTextBox;
class UScrollBox;
class UTextBlock;
class USkirmishSessionEntryWidget;
class USkirmishSessionSubsystem;
class UWorld;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSessionsMenuBackRequested);

/** Log in, choose a mode and view, then Host, Quick Match, or Find and Join a game */
UCLASS()
class SKIRMISH_API USkirmishSessionsMenuWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    /** The HUD listens to this and swaps back to the main menu */
    UPROPERTY(BlueprintAssignable, Category = "Menu")
    FOnSessionsMenuBackRequested OnBackRequested;

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

    UPROPERTY(EditDefaultsOnly, Category = "Menu")
    TSubclassOf<USkirmishSessionEntryWidget> SessionEntryClass;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> PlayerNameText;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> StatusText;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UEditableTextBox> CredentialBox;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> LoginButton;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UComboBoxString> GameTypeBox;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UComboBoxString> CameraModeBox;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> HostButton;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> QuickMatchButton;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> FindGamesButton;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> FindServersButton;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> BackButton;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UScrollBox> SessionList;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UComboBoxString> MatchTypeBox;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UComboBoxString> BotCountBox;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UComboBoxString> BotDifficultyBox;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> PlayOfflineButton;

    /** The match map, opened straight away for an offline game */
    UPROPERTY(EditDefaultsOnly, Category = "Menu")
    TSoftObjectPtr<UWorld> OfflineMap;

private:
    USkirmishSessionSubsystem* GetSkirmishSession() const;
    ESkirmishGameType GetSelectedGameType() const;
    void SetStatus(const FString& Message);

    int32 GetSelectedBotCount() const;
    int32 GetSelectedBotDifficulty() const;
    bool IsBotsOnlySelected() const;
    void StoreBotOptions();

    UFUNCTION()
    void HandlePlayOfflineClicked();

    UFUNCTION()
    void HandleLoginClicked();

    UFUNCTION()
    void HandleHostClicked();

    UFUNCTION()
    void HandleQuickMatchClicked();

    UFUNCTION()
    void HandleFindGamesClicked();

    UFUNCTION()
    void HandleFindServersClicked();

    UFUNCTION()
    void HandleBackClicked();

    UFUNCTION()
    void HandleCameraModeChanged(FString SelectedItem, ESelectInfo::Type SelectionType);

    UFUNCTION()
    void HandleLoginComplete(bool bWasSuccessful, const FString& PlayerName);

    UFUNCTION()
    void HandleSessionsFound(const TArray<FSkirmishSessionResult>& Results);

    UFUNCTION()
    void HandleHostComplete(bool bWasSuccessful);

    UFUNCTION()
    void HandleJoinComplete(bool bWasSuccessful);
};
