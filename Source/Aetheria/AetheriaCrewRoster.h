// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AetheriaCommandWidgets.h"
#include "AetheriaCrewRoster.generated.h"

class UVerticalBox;
class UAetheriaCrewRoster;

/** Carries one talk button's talk id to the roster (a button's click has no parameters) */
UCLASS()
class UAetheriaTalkButtonProxy : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY() FName Talk = NAME_None;
	UPROPERTY() TWeakObjectPtr<UAetheriaCrewRoster> Roster;

	UFUNCTION() void HandleClicked();
};

/** The crew roster: each officer's role, where they stand (the bible's bands, never a number), their bond, and the
 *  private talks on offer. The Captain chooses whom to speak with; nobody is spoken to on the Captain's behalf. */
UCLASS(Blueprintable)
class UAetheriaCrewRoster : public UAetheriaCommandWidget
{
	GENERATED_BODY()

public:

	/** Fills the rows from the campaign */
	UFUNCTION(BlueprintCallable, Category="Crew")
	void Setup();

	/** A talk button was pressed */
	void OnTalkChosen(FName Talk);

	/** Talk ids shown, in order (for tests and the playtest toolset) */
	UFUNCTION(BlueprintPure, Category="Crew")
	TArray<FName> GetShownTalks() const { return ShownTalks; }

	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UVerticalBox> Rows;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UButton> BackButton;

protected:

	virtual void BuildDefaultLayout() override;
	virtual void NativeConstruct() override;

private:

	UFUNCTION() void HandleBack();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAetheriaTalkButtonProxy>> Proxies;

	TArray<FName> ShownTalks;
	bool bChosen = false;
};
