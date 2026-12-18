#include "Vehicle/TunaSweeperATVRiderAnimInstance.h"
#include "Vehicle/TunaSweeperATVActor.h"
#include "Vehicle/TunaSweeperVehicleMountComponent.h"
#include "Character/TunaSweeperTopDownCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Interaction/TunaSweeperRaidLiftActor.h"
#include "Interaction/LiftLaunchShot.h"

namespace
{
	struct FRiderProxy : FAnimInstanceProxy
	{
		using FAnimInstanceProxy::FAnimInstanceProxy;
		bool bValid = false;
		bool bChair = false;
		bool bFittedSeat = false;
		float Brace = 0.f;
		FVector Pelvis, Hands[2], Forward, Right, Up;
		FVector Ankles[2], ChassisForward, ChassisRight;
		virtual void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
		{
			FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
			bValid = false;
			bFittedSeat = false;
			const auto* Character = Cast<ATunaSweeperTopDownCharacter>(Instance->GetOwningActor());
			bChair = Instance->IsA<UTunaSweeperLiftChairAnimInstance>();
			if (bChair && Character)
			{
				const FTransform& MeshToSeat = Instance->GetSkelMeshComponent()->GetRelativeTransform();
				Forward = MeshToSeat.InverseTransformVectorNoScale(FVector::ForwardVector);
				Right = MeshToSeat.InverseTransformVectorNoScale(FVector::RightVector);
				Up = MeshToSeat.InverseTransformVectorNoScale(FVector::UpVector);
				Pelvis = MeshToSeat.InverseTransformPosition(FVector::ZeroVector);
				// The pad tops are 11.56 cm above the seated pelvis, centred at +/-27.51.
				// Leave room from wrist to knuckles so the fingers can wrap the rounded nose.
				Hands[0] = MeshToSeat.InverseTransformPosition(FVector(-.30, -24.34, 14.0));
				Hands[1] = MeshToSeat.InverseTransformPosition(FVector(-.30, 24.34, 14.0));
				const auto* Lift = Cast<ATunaSweeperRaidLiftActor>(Character->GetAttachParentActor());
				const float Time = Lift ? Lift->GetRideElapsed() : 0.f;
				Brace = FMath::SmoothStep(LiftLaunch::Surge-.15f, LiftLaunch::Exterior, Time)
					- FMath::SmoothStep(LiftLaunch::Fire, LiftLaunch::Fire+.20f, Time);
				bValid = true;
				return;
			}
			const auto* Mount = Character ? Character->GetVehicleMount() : nullptr;
			const auto* ATV = Mount ? Cast<ATunaSweeperATVActor>(Mount->GetOwner()) : nullptr;
			if (!ATV) return;
			// Resolve the attachment chain locally. World transforms can straddle the
			// physics update and otherwise make the wrists lag behind a moving ATV.
			const FTransform MeshToVehicle = Instance->GetSkelMeshComponent()->GetRelativeTransform()
				* Character->GetRootComponent()->GetRelativeTransform() * Mount->GetRelativeTransform()
				* ATV->VehicleMesh->GetSocketTransform(Mount->GetAttachSocketName(), RTS_Component);
			const FTransform Bar = ATV->VehicleMesh->GetSocketTransform(TEXT("handlebar"), RTS_Component);
			Forward = MeshToVehicle.InverseTransformVectorNoScale(Bar.GetUnitAxis(EAxis::X));
			Right = MeshToVehicle.InverseTransformVectorNoScale(Bar.GetUnitAxis(EAxis::Y));
			Up = MeshToVehicle.InverseTransformVectorNoScale(FVector::UpVector);
			// The ATV saddle and footrests stay in chassis space as the grips turn.
			// The truck shares this proxy and retains its steering-relative pose.
			auto Point = [&](FName Name) { return ATV->VehicleMesh->GetSocketTransform(Name, RTS_Component).GetLocation(); };
			bFittedSeat = ATV->VehicleMesh->DoesSocketExist(TEXT("rider_pelvis"));
			if (bFittedSeat)
			{
				ChassisForward = MeshToVehicle.InverseTransformVectorNoScale(FVector::ForwardVector);
				ChassisRight = MeshToVehicle.InverseTransformVectorNoScale(FVector::RightVector);
				Pelvis = MeshToVehicle.InverseTransformPosition(Point(TEXT("rider_pelvis")));
				Ankles[0] = MeshToVehicle.InverseTransformPosition(Point(TEXT("foot_l")) + FVector(0, 0, 7));
				Ankles[1] = MeshToVehicle.InverseTransformPosition(Point(TEXT("foot_r")) + FVector(0, 0, 7));
			}
			else
			{
				const FVector GripCenter = (Point(TEXT("grip_l")) + Point(TEXT("grip_r"))) * .5f;
				Pelvis = MeshToVehicle.InverseTransformPosition(GripCenter) - Forward * 26.f - Up * 18.f;
			}
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const FName Grip = Side == 0 ? TEXT("grip_l") : TEXT("grip_r");
				const FVector Offset = bFittedSeat ? FVector(-5, 0, 3.5) : FVector(-5, Side == 0 ? 22 : -22, 0);
				const FVector Wrist = Point(Grip) + Bar.TransformVectorNoScale(Offset);
				Hands[Side] = MeshToVehicle.InverseTransformPosition(Wrist);
			}
			bValid = true;
		}

		virtual bool Evaluate(FPoseContext& Output) override
		{
			Output.ResetToRefPose();
			if (!bValid) return true;
			const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
			TArray<FTransform> Pose;
			Pose.SetNum(Output.Pose.GetNumBones());
			TArray<int32> Parents;
			Parents.SetNum(Pose.Num());
			for (const FCompactPoseBoneIndex I : Output.Pose.ForEachBoneIndex())
			{
				Parents[I.GetInt()] = Bones.GetParentBoneIndex(I).GetInt();
				Pose[I.GetInt()] = Parents[I.GetInt()] < 0 ? Output.Pose[I] : Output.Pose[I] * Pose[Parents[I.GetInt()]];
			}
			const TArray<FTransform> Rest = Pose;
			auto Find = [&](FName Name)
			{
				const int32 MeshIndex = Bones.GetReferenceSkeleton().FindBoneIndex(Name);
				return MeshIndex < 0 ? INDEX_NONE : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex)).GetInt();
			};
			auto Move = [&](int32 Bone, const FVector& Position, const FQuat& Rotation)
			{
				if (Bone < 0) return;
				const FVector Origin = Pose[Bone].GetLocation();
				const FQuat Delta = Rotation * Pose[Bone].GetRotation().Inverse();
				for (int32 I = Bone; I < Pose.Num(); ++I)
				{
					int32 Parent = I;
					while (Parent > Bone) Parent = Parents[Parent];
					if (Parent != Bone) continue;
					Pose[I].SetLocation(Position + Delta.RotateVector(Pose[I].GetLocation() - Origin));
					Pose[I].SetRotation((Delta * Pose[I].GetRotation()).GetNormalized());
				}
			};
			const int32 Hip = Find(TEXT("pelvis"));
			if (Hip < 0) return true;
			Move(Hip, Pelvis, Pose[Hip].GetRotation());
			const int32 Spine = Find(TEXT("spine_01"));
			if (Spine >= 0)
			{
				// Luna's mesh faces +Y. Convert that reference direction to the steering frame.
				const FQuat Heading = FQuat::FindBetweenNormals(FVector::RightVector, Forward);
				FQuat Lean(Right, FMath::DegreesToRadians(bChair ? 7.f + 6.f*Brace : 12.f));
				if (bFittedSeat)
				{
					// Shift the shoulders toward the far grip at full lock. The hips
					// stay on the saddle and neither arm has to change length.
					const double Turn = FVector::DotProduct(Forward, ChassisRight);
					const FQuat Reach(ChassisForward, .4 * Turn);
					const FQuat Tuck(ChassisRight, .8 * Turn * Turn);
					Lean = Reach * Tuck * Lean;
				}
				Move(Spine, Pose[Spine].GetLocation(), Lean * Heading * Pose[Spine].GetRotation());
				const int32 Head = Find(TEXT("head"));
				if (Head >= 0) Move(Head, Pose[Head].GetLocation(), FQuat(Right, FMath::DegreesToRadians(bChair ? -7.f + 3.f*Brace : -8.f)) * Pose[Head].GetRotation());
			}
			auto Limb = [&](int32 A, int32 B, int32 C, FVector Target, const FVector& Pole, const FQuat& EndRotation)
			{
				if (A < 0 || B < 0 || C < 0) return;
				const FVector Start = Pose[A].GetLocation();
				const float Upper = FVector::Distance(Start, Pose[B].GetLocation());
				const float Lower = FVector::Distance(Pose[B].GetLocation(), Pose[C].GetLocation());
				const FVector Direction = (Target - Start).GetSafeNormal();
				const float Length = FMath::Clamp(float(FVector::Distance(Start, Target)), FMath::Abs(Upper-Lower)+.01f, Upper+Lower-.01f);
				Target = Start + Direction * Length;
				const float Along = (Upper*Upper + Length*Length - Lower*Lower) / (2*Length);
				const FVector Bend = FVector::VectorPlaneProject(Pole - Start, Direction).GetSafeNormal();
				const FVector Joint = Start + Direction*Along + Bend*FMath::Sqrt(FMath::Max(0.f, Upper*Upper-Along*Along));
				Move(A, Start, FQuat::FindBetweenNormals((Pose[B].GetLocation()-Start).GetSafeNormal(), (Joint-Start).GetSafeNormal()) * Pose[A].GetRotation());
				Move(B, Joint, FQuat::FindBetweenNormals((Pose[C].GetLocation()-Joint).GetSafeNormal(), (Target-Joint).GetSafeNormal()) * Pose[B].GetRotation());
				Move(C, Target, EndRotation);
			};
			for (int32 Side=0; Side<2; ++Side)
			{
				const FString Suffix = Side == 0 ? TEXT("_l") : TEXT("_r");
				const float Sign = Side == 0 ? -1.f : 1.f;
				const int32 Hand = Find(FName(*(TEXT("hand")+Suffix)));
				const int32 Foot = Find(FName(*(TEXT("foot")+Suffix)));
				const int32 Finger = Find(FName(*(TEXT("middle_01")+Suffix)));
				if (Hand < 0 || Foot < 0 || Finger < 0) continue;
				const FVector Palm = (Rest[Finger].GetLocation() - Rest[Hand].GetLocation()).GetSafeNormal();
				FQuat HandRotation = FQuat::FindBetweenNormals(Palm, (Forward-Up*.15f).GetSafeNormal()) * Rest[Hand].GetRotation();
				FVector ElbowPole = Pelvis-Forward*5+Right*Sign*35+Up*12;
				FVector CurlAxis = Right;
				if (bChair)
				{
					ElbowPole = Pelvis-Forward*6.3+Right*Sign*17+Up*9;
					const int32 Index = Find(FName(*(TEXT("index_01")+Suffix)));
					const int32 Pinky = Find(FName(*(TEXT("pinky_01")+Suffix)));
					if (Index >= 0 && Pinky >= 0)
					{
						// Constrain roll as well as reach. Both palms face the pad, thumbs inwards.
						const FVector Knuckles = Rest[Pinky].GetLocation() - Rest[Index].GetLocation();
						const FQuat From = FRotationMatrix::MakeFromXY(Palm, Knuckles).ToQuat();
						const FQuat To = FRotationMatrix::MakeFromXY(Forward+Right*Sign*.635-Up*.20, Right*Sign+Up*.48).ToQuat();
						HandRotation = To * From.Inverse() * Rest[Hand].GetRotation();
						CurlAxis = (Right-Forward*Sign*.635).GetSafeNormal();
					}
				}
				Limb(Find(FName(*(TEXT("upperarm")+Suffix))), Find(FName(*(TEXT("lowerarm")+Suffix))), Hand, Hands[Side], ElbowPole, HandRotation);
				const int32 Thigh = Find(FName(*(TEXT("thigh")+Suffix)));
				const int32 Calf = Find(FName(*(TEXT("calf")+Suffix)));
				if (bFittedSeat)
				{
					const FVector KneePole = Pelvis + ChassisForward * 46 + ChassisRight * (Sign * 34);
					const FQuat Heading = FQuat::FindBetweenNormals(FVector::RightVector, ChassisForward);
					Limb(Thigh, Calf, Foot, Ankles[Side], KneePole, Heading * Rest[Foot].GetRotation());
				}
				else if (Thigh >= 0 && Calf >= 0)
				{
					const float ThighLength = FVector::Distance(Rest[Thigh].GetLocation(), Rest[Calf].GetLocation());
					const float ShinLength = FVector::Distance(Rest[Calf].GetLocation(), Rest[Foot].GetLocation());
					// The truck has no fitted ankle targets.
					const FVector ThighDirection = (Forward*.84f + Right*Sign*.18f - Up*.51f).GetSafeNormal();
					const FVector ShinDirection = (-Forward*.15f + Right*Sign*.04f - Up*.99f).GetSafeNormal();
					const FVector Ankle = bChair ? Pelvis+Forward*2+Right*Sign*10-Up*36
						: Pose[Thigh].GetLocation() + ThighDirection*ThighLength + ShinDirection*ShinLength;
					const FQuat FootHeading = FQuat::FindBetweenNormals(FVector::RightVector, Forward);
					Limb(Thigh, Calf, Foot, Ankle, Pelvis+Forward*60+Right*Sign*15-Up*12, FootHeading*Rest[Foot].GetRotation());
				}
				// The index and middle fingers reach further beyond the front than the little finger.
				constexpr const TCHAR* Fingers[] = {TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky")};
				constexpr float ExtraCurl[] = { 7.f, 4.5f, 1.5f, 0.f };
				constexpr float SeatCurl[] = { 20.f, 16.f, 9.f };
				for (int32 Digit=0; Digit<UE_ARRAY_COUNT(Fingers); ++Digit)
				{
					for (int32 Joint=1; Joint<=3; ++Joint)
					{
						const int32 Bone = Find(FName(*FString::Printf(TEXT("%s_0%d%s"), Fingers[Digit], Joint, *Suffix)));
						const float Curl = bChair ? SeatCurl[Joint-1] + ExtraCurl[Digit] + Brace : (Joint==1 ? 10.f : 45.f);
						if (Bone >= 0) Move(Bone, Pose[Bone].GetLocation(), FQuat(CurlAxis, FMath::DegreesToRadians(Curl)) * Pose[Bone].GetRotation());
					}
				}
			}
			for (const FCompactPoseBoneIndex I : Output.Pose.ForEachBoneIndex())
			{
				Output.Pose[I] = Parents[I.GetInt()] < 0 ? Pose[I.GetInt()] : Pose[I.GetInt()].GetRelativeTransform(Pose[Parents[I.GetInt()]]);
			}
			return true;
		}
	};
}
FAnimInstanceProxy* UTunaSweeperATVRiderAnimInstance::CreateAnimInstanceProxy() { return new FRiderProxy(this); }
void UTunaSweeperATVRiderAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) { delete Proxy; }
