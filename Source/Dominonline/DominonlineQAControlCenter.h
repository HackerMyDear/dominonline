#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DominoInitial13Scenarios.h"
#include "DominonlineQAControlCenter.generated.h"

class ADominoPlayerController;
class UButton;
class UBorder;
class UHorizontalBox;
class UScrollBox;
class USizeBox;
class UTextBlock;
class UVerticalBox;

/** Standalone-PIE-only dashboard. It never owns profile, reward or match authority. */
UCLASS()
class DOMINONLINE_API UDominonlineQAControlCenter : public UUserWidget
{
	GENERATED_BODY()

public:
#if WITH_EDITOR && !UE_BUILD_SHIPPING
	void InitializeForController(ADominoPlayerController* InController);
	void CloseControlCenter();
	FString GetPremiumGameplayDiagnostic() const;
	FString GetMaster6Diagnostic() const;
#if WITH_DEV_AUTOMATION_TESTS
	void ShowPremiumVisualsForTest() { SelectPremiumVisuals(); }
#endif
#endif

protected:
#if WITH_EDITOR && !UE_BUILD_SHIPPING
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
#endif

private:
#if WITH_DEV_AUTOMATION_TESTS
    friend struct FDominonlineMaster6Accessor;
#endif
#if WITH_EDITORONLY_DATA
	UPROPERTY(Transient) TObjectPtr<ADominoPlayerController> Controller;
	UPROPERTY(Transient) TObjectPtr<UBorder> MainFrame;
	UPROPERTY(Transient) TObjectPtr<USizeBox> DesignSize;
	UPROPERTY(Transient) TObjectPtr<UScrollBox> NavigationScroll;
	UPROPERTY(Transient) TObjectPtr<UScrollBox> MobileNavigation;
	UPROPERTY(Transient) TObjectPtr<UScrollBox> WorkspaceScroll;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> NavigationItems;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> MobileNavigationItems;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> Workspace;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> EnvironmentStatus;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ProfileStatus;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> MatchStatus;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TestStatus;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ActivityLogText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Initial13LiveText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> UXLiveText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PremiumVisualLiveText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Master6LiveText;
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> Initial13SimulationButtons;
	UPROPERTY(Transient) TArray<TObjectPtr<UButton>> ModuleButtons;
	UPROPERTY(Transient) TObjectPtr<USizeBox> NavigationSize;
	UPROPERTY(Transient) TObjectPtr<USizeBox> MobileNavigationSize;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> LandscapeLayout;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> PortraitLayout;
#endif
#if WITH_EDITOR && !UE_BUILD_SHIPPING
	FIntPoint LastViewport = FIntPoint::ZeroValue;
	TArray<FString> ActivityLog;
	FString LastTestStatus = TEXT("NOT RUN");
	int32 ActiveModule = 0;
	bool bPortrait = false;
	bool bPreviousCursorVisible = false;
	bool bBuilt = false;
	float DiagnosticRefreshSeconds = 0.f;
	FDominoInitial13PointRule Initial13Simulator;
	FDominoSetScoreState Initial13SimulatorScores;
	TArray<FDominoInitial13ScenarioResult> Initial13History;
	FString Initial13Output;
	FString GetInitial13Diagnostic() const;
	FString GetUXDiagnostic() const;
	UFUNCTION() void SelectMobileUX();
	UFUNCTION() void SelectPremiumVisuals();
	UFUNCTION() void SelectMaster6Multiplayer();
	UFUNCTION() void HandleMaster6Tests();
	UFUNCTION() void HandleUXCameraTests();
	UFUNCTION() void HandleUXMenuTests();
	UFUNCTION() void HandleUXHandTests();
	UFUNCTION() void HandleUXDragTests();
	UFUNCTION() void HandleUXAllTests();
	void RunInitial13Scenario(int32 Index);
	void RecordInitial13Result(const FDominoInitial13ScenarioResult& Result);
	bool CanRunInitial13(FString& Reason) const;
	UFUNCTION() void SelectInitial13();
	UFUNCTION() void HandleInitial13Commit35();
	UFUNCTION() void HandleInitial13Expire31();
	UFUNCTION() void HandleInitial13Interrupt();
	UFUNCTION() void HandleInitial13Opponent21();
	UFUNCTION() void HandleInitial13Expire21();
	UFUNCTION() void HandleInitial13Immediate();
	UFUNCTION() void HandleInitial13Opening();
	UFUNCTION() void HandleInitial13All();
	UFUNCTION() void HandleInitial13Reset();
	UFUNCTION() void HandleInitial13Automation();

	void Build();
	void UpdateResponsiveLayout(FIntPoint Viewport);
	void RefreshSnapshot();
	void RenderModule();
	void AppendActivity(const FString& Message, bool bError = false);
	void AddNavigationButton(const TCHAR* Caption, FName Handler);
	void AddActionButton(UVerticalBox* Parent, const TCHAR* Caption, FName Handler, bool bPrimary = false);
	void AddText(UVerticalBox* Parent, const FString& Value, int32 Size, const FLinearColor& Color, float BottomPadding = 6.f);
	bool IsSafeContext(FString& OutReason) const;
	bool HasAuthenticatedSession() const;
	FString GetMatchSnapshot() const;
	void RunAutomationTest(const TCHAR* TestName);
	void RunCurrentMatchSimulation();
	void RunFastMatchCompletionTest();
	void RunRulesTests();
	void RunHandRulesTest();
	void RunBotTests();
	void RunRewardTests();
	void RunProfileTests();
	void RunResponsiveUITest();
	void RunCameraTests();
	void RunTransportTests();
	void CapturePerformanceSnapshot();
	void ExportSanitizedReport();
	void StartOfflineBotMatch();
	void PreviewVictory();
	void PreviewDefeat();
	void PreviewLevelUp();
	void ResetRewardPreview();
	void ToggleCameraMode();
	void FitCamera();
	void ResetCamera();
	void StartLocalMock();
	void AdvanceLocalMockMove();
	void AdvanceLocalMockPass();
	void CompleteLocalMockRound();
	void SimulateLocalMockDisconnect();
	void RecoverLocalMock();
	void DisconnectLocalMock();
	void ToggleStatFPS();
	void ToggleStatUnit();
	void ClearActivityLog();

	UFUNCTION() void SelectMatchControl();
	UFUNCTION() void SelectDominoRules();
	UFUNCTION() void SelectBotAI();
	UFUNCTION() void SelectRewards();
	UFUNCTION() void SelectProfile();
	UFUNCTION() void SelectUI();
	UFUNCTION() void SelectCamera();
	UFUNCTION() void SelectLocalMultiplayer();
	UFUNCTION() void SelectNetworkFaults();
	UFUNCTION() void SelectPerformance();
	UFUNCTION() void SelectTestRunner();
	UFUNCTION() void SelectLogs();
	UFUNCTION() void HandleRefresh();
	UFUNCTION() void HandleStartOfflineBotMatch();
	UFUNCTION() void HandleRunCurrentMatchSimulation();
	UFUNCTION() void HandleRunFastMatchCompletionTest();
	UFUNCTION() void HandleRunRulesTests();
	UFUNCTION() void HandleRunBotTests();
	UFUNCTION() void HandleRunRewardTests();
	UFUNCTION() void HandleRunProfileTests();
	UFUNCTION() void HandleRunResponsiveUITest();
	UFUNCTION() void HandleRunCameraTests();
	UFUNCTION() void HandleRunTransportTests();
	UFUNCTION() void HandlePreviewVictory();
	UFUNCTION() void HandlePreviewDefeat();
	UFUNCTION() void HandlePreviewLevelUp();
	UFUNCTION() void HandleResetRewardPreview();
	UFUNCTION() void HandleToggleCameraMode();
	UFUNCTION() void HandleFitCamera();
	UFUNCTION() void HandleStartLocalMock();
	UFUNCTION() void HandleAdvanceLocalMockMove();
	UFUNCTION() void HandleAdvanceLocalMockPass();
	UFUNCTION() void HandleCompleteLocalMockRound();
	UFUNCTION() void HandleSimulateLocalMockDisconnect();
	UFUNCTION() void HandleRecoverLocalMock();
	UFUNCTION() void HandleDisconnectLocalMock();
	UFUNCTION() void HandleCapturePerformanceSnapshot();
	UFUNCTION() void HandleToggleStatFPS();
	UFUNCTION() void HandleToggleStatUnit();
	UFUNCTION() void HandleExportSanitizedReport();
	UFUNCTION() void HandleClearActivityLog();
	UFUNCTION() void HandleClose();
	UFUNCTION() void HandleRunHandRulesTest();
	UFUNCTION() void HandleResetCamera();
#endif
};
