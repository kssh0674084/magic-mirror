#include "JMGameMode.h"
#include "JMPawn.h"
#include "JMPlayerController.h"

AJMGameMode::AJMGameMode()
{
	DefaultPawnClass = AJMPawn::StaticClass();
	PlayerControllerClass = AJMPlayerController::StaticClass();
}
