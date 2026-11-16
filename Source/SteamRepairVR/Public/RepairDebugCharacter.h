// SteamRepairVR - VR gözlüğü olmadan test karakteri
//
// Kontroller (input asset'i gerekmez, hepsi kodda oluşturuluyor):
//   WASD          : yürü
//   Mouse         : bak
//   Space         : zıpla
//   Sol tık       : SAĞ el tut / bırak
//   Sağ tık       : SOL el tut / bırak
//   Sol Alt + Mouse : sağ eldeki objeyi döndür (inceleme)
//   Mouse tekerleği : sağ eldeki objeye döndürme girdisi (tornavida: yukarı = sık, aşağı = gevşet)
//   E             : sağ eldeki objeyi "kullan" (tornavida: baktığın vidaya tak / ayır)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "RepairDebugCharacter.generated.h"

class UCameraComponent;
class URepairHandComponent;
class UInputMappingContext;
class UInputAction;
struct FInputActionValue;

UCLASS()
class STEAMREPAIRVR_API ARepairDebugCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ARepairDebugCharacter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair Debug")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair Debug")
	TObjectPtr<URepairHandComponent> RightHand;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Repair Debug")
	TObjectPtr<URepairHandComponent> LeftHand;

	/** İnceleme modunda mouse ile döndürme hızı. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Debug")
	float InspectRotateSpeed = 2.f;

	/** Mouse tekerleğinin bir çentiği kaç derece döndürme sayılsın. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Debug")
	float WheelStepDegrees = 90.f;

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void NotifyControllerChanged() override;

private:
	void BuildInput();

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void GrabRight();
	void GrabLeft();
	void InspectStarted() { bInspecting = true; }
	void InspectCompleted() { bInspecting = false; }
	void ToolRotate(const FInputActionValue& Value);
	void UseStarted();
	void UseCompleted();

	bool bInspecting = false;

	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> MappingContext;
	UPROPERTY(Transient) TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> JumpAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> GrabRightAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> GrabLeftAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> InspectAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ToolRotateAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> UseAction;
};
