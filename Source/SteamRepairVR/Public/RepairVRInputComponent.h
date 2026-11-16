// SteamRepairVR - VR eller ve input
//
// Template'in BP_XRPawn'ından türetilen pawn'a bu component'i EKLEMEN YETERLİ:
//   - Oyun başında iki RepairHand oluşturur ve kontrolcülere (MotionControllerLeftGrip /
//     MotionControllerRightGrip) takar. Eller Proximity modunda çalışır.
//   - Template'in kendi input aksiyonlarını dinler:
//       Grip  (IA_Grab_*_Pressed / Released) -> tut / bırak
//       Tetik (IA_Hand_IndexCurl_*)          -> "kullan" (HandleUse)
//       Joystick (LocomotionAction, Axis2D)  -> bakılan yöne yürüme (smooth locomotion)
//   - Template'in kendi davranışları (dönme, el animasyonu, menü) aynen çalışır.
//     Işınlanmayı kapatmak için IMC_Default'tan IA_Move satırını sil.
// Tick yok: input olay tabanlı, sadece başlangıçta input bağlanana kadar kısa bir deneme timer'ı var.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RepairVRInputComponent.generated.h"

class URepairHandComponent;
class UInputAction;
struct FInputActionValue;

UCLASS(ClassGroup = (Repair), meta = (BlueprintSpawnableComponent))
class STEAMREPAIRVR_API URepairVRInputComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URepairVRInputComponent();

	// ---------- Ellerin takılacağı kontrolcüler (pawn'daki component isimleri) ----------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair VR")
	FName LeftControllerName = TEXT("MotionControllerLeftGrip");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair VR")
	FName RightControllerName = TEXT("MotionControllerRightGrip");

	/** Elin kontrolcüye göre konumu (avuç içi için ince ayar). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair VR")
	FVector HandOffset = FVector(2.f, 0.f, 0.f);

	/** Elin yakalama yarıçapı (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair VR")
	float GrabRadius = 10.f;

	/** VR'da parça bırakırken slotlara eklenen küçük tolerans (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair VR")
	float SnapAssist = 4.f;

	/** Yakalama küresini çiz (ayar yaparken). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repair VR|Debug")
	bool bDrawGrabDebug = false;

	// ---------- Input aksiyonları (varsayılan: template'inkiler) ----------

	UPROPERTY(EditAnywhere, Category = "Repair VR|Input")
	TObjectPtr<UInputAction> GrabLeftPressedAction;

	UPROPERTY(EditAnywhere, Category = "Repair VR|Input")
	TObjectPtr<UInputAction> GrabLeftReleasedAction;

	UPROPERTY(EditAnywhere, Category = "Repair VR|Input")
	TObjectPtr<UInputAction> GrabRightPressedAction;

	UPROPERTY(EditAnywhere, Category = "Repair VR|Input")
	TObjectPtr<UInputAction> GrabRightReleasedAction;

	/** Tetik ekseni (0..1). */
	UPROPERTY(EditAnywhere, Category = "Repair VR|Input")
	TObjectPtr<UInputAction> UseLeftAxisAction;

	UPROPERTY(EditAnywhere, Category = "Repair VR|Input")
	TObjectPtr<UInputAction> UseRightAxisAction;

	/**
	 * Yürüme için 2D joystick aksiyonu (Axis2D). Editörde oluşturup IMC_Default'a eklemen gerekir
	 * (OpenXR sadece kayıtlı mapping context'lerdeki tuşları tanır). Boşsa yürüme kapalı.
	 */
	UPROPERTY(EditAnywhere, Category = "Repair VR|Locomotion")
	TObjectPtr<UInputAction> LocomotionAction;

	/** Yürüme hızı (cm/sn). VR'da 120-200 arası rahattır. */
	UPROPERTY(EditAnywhere, Category = "Repair VR|Locomotion", meta = (ClampMin = "0.0"))
	float MoveSpeed = 150.f;

	/** Joystick ölü bölgesi (küçük titremeler yürütmesin). */
	UPROPERTY(EditAnywhere, Category = "Repair VR|Locomotion", meta = (ClampMin = "0.0", ClampMax = "0.9"))
	float StickDeadzone = 0.15f;

	/** Tetik bu değeri geçince "kullan" basılı, ReleaseThreshold altına inince bırakıldı. */
	UPROPERTY(EditAnywhere, Category = "Repair VR|Input")
	float UsePressThreshold = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Repair VR|Input")
	float UseReleaseThreshold = 0.35f;

	// ---------- Durum ----------

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair VR|State")
	TObjectPtr<URepairHandComponent> LeftHand;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair VR|State")
	TObjectPtr<URepairHandComponent> RightHand;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	URepairHandComponent* CreateHand(FName ControllerName, const TCHAR* HandName);
	void TryBindInput();

	void GrabLeft();
	void ReleaseLeft();
	void GrabRight();
	void ReleaseRight();

	void Locomotion(const FInputActionValue& Value);

	void UseLeftAxis(const FInputActionValue& Value);
	void UseLeftCompleted(const FInputActionValue& Value);
	void UseRightAxis(const FInputActionValue& Value);
	void UseRightCompleted(const FInputActionValue& Value);
	void UpdateUse(URepairHandComponent* Hand, bool& bPressedState, float AxisValue);

	FTimerHandle BindRetryTimer;
	int32 BindAttempts = 0;
	bool bInputBound = false;
	bool bUseLeftPressed = false;
	bool bUseRightPressed = false;
};
