// Copyright Natali Caggiano. All Rights Reserved.

#include "ScriptExecutionManager.h"
#include "ScriptPermissionDialog.h"
#include "UnrealClaudeModule.h"
#include "UnrealClaudeSettings.h"
#include "UnrealClaudeUtils.h"
#include "JsonUtils.h"
#include "MCP/MCPParamValidator.h"

#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformProcess.h"
#include "Async/TaskGraphInterfaces.h"
#include "Editor.h"
#include "Engine/World.h"
#include "EngineUtils.h"

#if WITH_LIVE_CODING
#include "ILiveCodingModule.h"
#endif

FScriptExecutionResult FScriptExecutionManager::ExecuteConsole(
	const FString& ScriptContent,
	const FString& Description)
{
	if (!GEditor)
	{
		return FScriptExecutionResult::Error(TEXT("Editor not available"));
	}

	UWorld* World = GEditor->GetEditorWorldContext().World();
	if (!World)
	{
		return FScriptExecutionResult::Error(TEXT("No active world"));
	}

	TArray<FString> Commands;
	ScriptContent.ParseIntoArrayLines(Commands, true);

	FUnrealClaudeOutputDevice OutputDevice;
	FString AllOutput;
	int32 ExecutedCount = 0;
	int32 SkippedCount = 0;

	for (const FString& RawCommand : Commands)
	{
		FString Command = RawCommand.TrimStartAndEnd();

		if (Command.IsEmpty() || Command.StartsWith(TEXT("#")) || Command.StartsWith(TEXT("//")))
		{
			continue;
		}

		if (Command.Contains(TEXT("@UnrealClaude")) || Command.Contains(TEXT("@Name:")) ||
			Command.Contains(TEXT("@Description:")) || Command.Contains(TEXT("@Created:")))
		{
			continue;
		}

		FString ValidationError;
		if (!FMCPParamValidator::ValidateConsoleCommand(Command, ValidationError))
		{
			AllOutput += FString::Printf(TEXT("Skipped blocked command: %s (%s)\n"), *Command, *ValidationError);
			SkippedCount++;
			continue;
		}

		OutputDevice.Clear();
		const bool bExecuted = GEditor->Exec(World, *Command, OutputDevice);
		AllOutput += FString::Printf(TEXT("> %s\n%s\n"), *Command, *OutputDevice.GetTrimmedOutput());

		if (bExecuted)
		{
			ExecutedCount++;
		}
		else
		{
			SkippedCount++;
			AllOutput += FString::Printf(TEXT("[Execution failed or unsupported: %s]\n"), *Command);
		}
	}

	FScriptHistoryEntry Entry;
	Entry.ScriptType = EScriptType::Console;
	Entry.Filename = FString::Printf(TEXT("console_%d.txt"), ScriptCounter);
	Entry.Description = Description;
	Entry.bSuccess = ExecutedCount > 0 && SkippedCount == 0;
	Entry.ResultMessage = FString::Printf(TEXT("Executed %d commands; skipped %d"), ExecutedCount, SkippedCount);
	AddToHistory(Entry);
	ScriptCounter++;

	if (ExecutedCount == 0)
	{
		return FScriptExecutionResult::Error(TEXT("No console commands were executed"), AllOutput);
	}

	if (SkippedCount > 0)
	{
		return FScriptExecutionResult::Success(
			FString::Printf(TEXT("Executed %d console commands; skipped %d"), ExecutedCount, SkippedCount),
			AllOutput);
	}

	return FScriptExecutionResult::Success(
		FString::Printf(TEXT("Executed %d console commands"), ExecutedCount),
		AllOutput);
}
