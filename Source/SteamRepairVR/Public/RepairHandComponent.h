// SteamRepairVR - El
//
// Hem FP debug karakterinde hem VR pawn'da aynı "el" component'i kullanılır.
//   - FP:  GrabMode = Trace     (kameradan ileri ışın atar)
//   - VR:  GrabMode = Proximity (elin etrafındaki en yakın objeyi alır)
// El, objelerle sadece IRepairInteractable üzerinden konuşur.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "RepairHandComponent.generated.h"

UENUM(BlueprintType)
enum class ERepairGrabMode : uint8
{
	/** Bakılan yöne ışın atar (FP debug). */
	Trace,
	/** Elin etrafındaki en yakın objeyi alır (VR). */
	Proximity
};

UCLASS(ClassGroup = (Repair), meta = (BlueprintSpawnableComponent))
class STEAMREPAIRVR_API URepairHandComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	URepairHandComponent();

	// ---------- Ayarlar ----------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Hand")
	ERepairGrabMode GrabMode = ERepairGrabMode::Proximity;

	/** Trace modunda ışın uzunluğu (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Hand")
	float TraceDistance = 250.f;

	/** Proximity modunda yakalama yarıçapı (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Hand")
	float GrabRadius = 10.f;

	/** True: tutulan obje elin tam önüne gelir (FP). False: olduğu yerde ele bağlanır (VR). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Hand")
	bool bSnapHeldToHand = false;

	/** Bu elle bırakılan parça için slotların snap mesafesine eklenen tolerans (cm). FP'de büyük, VR'da 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Hand", meta = (ClampMin = "0.0"))
	float SnapAssist = 0.f;

	/** Trace modunda ışının çıkış noktası (FP'de kamera). Boşsa elin kendisi. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Hand")
	TObjectPtr<USceneComponent> TraceOrigin;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Repair Hand|Debug")
	bool bDrawDebug = false;

	// ---------- Durum ----------

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Repair Hand|State")
	TObjectPtr<AActor> HeldActor;

	// ---------- Fonksiyonlar ----------

	UFUNCTION(BlueprintPure, Category = "Repair Hand")
	bool IsHolding() const { return IsValid(HeldActor); }

	/** Bir şey tutmayı dene. Başarılıysa true. */
	UFUNCTION(BlueprintCallable, Category = "Repair Hand")
	bool TryGrab();

	/** Tutulanı bırak. */
	UFUNCTION(BlueprintCallable, Category = "Repair Hand")
	void Release();

	/** Elde bir şey varsa bırak, yoksa tutmayı dene (FP tek tuş). */
	UFUNCTION(BlueprintCallable, Category = "Repair Hand")
	void ToggleGrab();

	/** Elin kendisini döndürür, tutulan obje de döner (FP inceleme). */
	UFUNCTION(BlueprintCallable, Category = "Repair Hand")
	void RotateHeld(FRotator DeltaRotation);

	/** Tutulan objeye döndürme girdisi gönderir (tornavida vb.). */
	UFUNCTION(BlueprintCallable, Category = "Repair Hand")
	void ApplyRotationToHeld(float DeltaDegrees);

	/** Tutulan objeye "kullan" girdisi gönderir. */
	UFUNCTION(BlueprintCallable, Category = "Repair Hand")
	void UseHeld(bool bPressed);

	/** Elin "nişan" ışını (Trace modunda kamera, değilse elin kendisi). */
	UFUNCTION(BlueprintPure, Category = "Repair Hand")
	void GetAimRay(FVector& OutStart, FVector& OutDirection) const;

	/** Obje başka bir ele geçtiğinde çağrılır: bırakmadan unut. */
	void ForgetHeld() { HeldActor = nullptr; }

protected:
	virtual void BeginPlay() override;

private:
	AActor* FindTarget() const;
	AActor* FindTargetByTrace() const;
	AActor* FindTargetByProximity() const;
	bool IsGrabbable(AActor* Actor) const;
	void GatherOtherHandsHeldActors(TArray<AActor*>& OutActors) const;

	FRotator InitialRelativeRotation = FRotator::ZeroRotator;
};
