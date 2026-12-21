// Tests del modo captura de la arena de pruebas (-arenashot=<archivo>).
#include "Misc/AutomationTest.h"
#include "Arena/TestArenaGameMode.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTestArenaShotArgAbsentTest, "CellZero.Arena.ShotArgAbsent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTestArenaShotArgAbsentTest::RunTest(const FString& Parameters)
{
	FString Name;
	const bool bFound = ATestArenaGameMode::TryParseArenaShotName(TEXT("-game -windowed"), Name);
	TestFalse(TEXT("Sin -arenashot no hay nombre"), bFound);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTestArenaShotArgParsedTest, "CellZero.Arena.ShotArgParsed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTestArenaShotArgParsedTest::RunTest(const FString& Parameters)
{
	FString Name;
	const bool bFound = ATestArenaGameMode::TryParseArenaShotName(TEXT("-game -arenashot=arena_test.png -windowed"), Name);
	TestTrue(TEXT("Con -arenashot se encuentra"), bFound);
	TestEqual(TEXT("Nombre de la captura"), Name, FString(TEXT("arena_test.png")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTestArenaShotArgEmptyTest, "CellZero.Arena.ShotArgEmptyIgnored",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTestArenaShotArgEmptyTest::RunTest(const FString& Parameters)
{
	FString Name;
	const bool bFound = ATestArenaGameMode::TryParseArenaShotName(TEXT("-arenashot= -windowed"), Name);
	TestFalse(TEXT("Valor vacio se ignora"), bFound);
	return true;
}
