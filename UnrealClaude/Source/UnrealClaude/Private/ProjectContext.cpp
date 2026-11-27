// Copyright Natali Caggiano. All Rights Reserved.

#include "ProjectContext.h"
#include "UnrealClaudeConstants.h"
#include "UnrealClaudeModule.h"
#include "Editor.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "EngineUtils.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Blueprint.h"
#include "Misc/App.h"

FProjectContextManager& FProjectContextManager::Get()
{
	static FProjectContextManager Instance;
	return Instance;
}

FProjectContextManager::FProjectContextManager()
	: bHasContext(false)
{
}

const FProjectContext& FProjectContextManager::GetContext(bool bForceRefresh)
{
	if (!bHasContext || bForceRefresh)
	{
		RefreshContext();
	}

	FScopeLock Lock(&ContextLock);
	return CachedContext;
}

void FProjectContextManager::RefreshContext()
{
	FScopeLock Lock(&ContextLock);

	UE_LOG(LogUnrealClaude, Log, TEXT("Refreshing project context..."));

	FProjectContext NewContext;
	NewContext.ProjectName = FApp::GetProjectName();
	NewContext.ProjectPath = FPaths::ProjectDir();
	NewContext.SourcePath = FPaths::Combine(FPaths::ProjectDir(), TEXT("Source"));
	NewContext.EngineVersion = FEngineVersion::Current().ToString();
	NewContext.GatheredAt = FDateTime::Now();

	CachedContext = MoveTemp(NewContext);
	ScanSourceFiles();
	ParseUClasses();
	GatherLevelActors();
	CountAssets();

	bHasContext = true;

	UE_LOG(LogUnrealClaude, Log, TEXT("Project context gathered:"));
	UE_LOG(LogUnrealClaude, Log, TEXT("  - Source files: %d"), CachedContext.SourceFiles.Num());
	UE_LOG(LogUnrealClaude, Log, TEXT("  - UCLASS types: %d"), CachedContext.UClasses.Num());
	UE_LOG(LogUnrealClaude, Log, TEXT("  - Level actors: %d"), CachedContext.LevelActors.Num());
	UE_LOG(LogUnrealClaude, Log, TEXT("  - Total assets: %d"), CachedContext.AssetCount);
}
