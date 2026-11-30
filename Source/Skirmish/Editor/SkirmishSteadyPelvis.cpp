// Editor-only tool : takes the bob and twist out of the hips of movement clips.
// Usage in the editor's Cmd box :
//   Skirmish.SteadyPelvis <IdleClipPath> <SourceClip> <DestinationClip> [<SourceClip> <DestinationClip> ...]
// Every pelvis key of each clip gets the idle's pelvis rotation and height. Forward and sideways travel are kept.

#if WITH_EDITOR

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/Skeleton.h"

#define LOCTEXT_NAMESPACE "SkirmishSteadyPelvis"

// The pelvis key in component space : the pelvis is a child of root, so root's key is applied on top
static FTransform GetRootKey(UAnimSequence* Clip, int32 KeyIndex)
{
	const FName Root(TEXT("root"));
	const IAnimationDataModel* Model = Clip->GetDataModel();

	if (Model && Model->IsValidBoneTrackName(Root))
	{
		TArray<FTransform> RootKeys;
		Model->GetBoneTrackTransforms(Root, RootKeys);

		if (RootKeys.Num() > 0)
		{
			return RootKeys[FMath::Min(KeyIndex, RootKeys.Num() - 1)];
		}
	}

	const USkeleton* Skeleton = Clip->GetSkeleton();
	return Skeleton ? Skeleton->GetReferenceSkeleton().GetRefBonePose()[0] : FTransform::Identity;
}

static void SteadyPelvis(const TArray<FString>& Args)
{
	// Args : Idle, then pairs of Source and Destination. Keys are read from Source and written into Destination,
	// so the originals are never touched and the command can be run again safely
	if (Args.Num() < 3 || (Args.Num() - 1) % 2 != 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("SteadyPelvis : give the idle clip, then pairs of source clip and destination clip"));
		return;
	}

	const FName Pelvis(TEXT("pelvis"));

	// "self" : each clip keeps its own average height and angle, only the bob and twist go
	const bool bUseOwnAverage = Args[0].Equals(TEXT("self"), ESearchCase::IgnoreCase);
	FTransform IdlePelvis = FTransform::Identity;
	UAnimSequence* Idle = nullptr;

	if (!bUseOwnAverage)
	{
		Idle = LoadObject<UAnimSequence>(nullptr, *Args[0]);

		if (!Idle || !Idle->GetDataModel())
		{
			UE_LOG(LogTemp, Warning, TEXT("SteadyPelvis : idle clip not found : %s"), *Args[0]);
			return;
		}

		// The idle's pelvis in component space : this is the height and the angle every key gets
		IdlePelvis = Idle->GetDataModel()->GetBoneTrackTransform(Pelvis, FFrameNumber(0)) * GetRootKey(Idle, 0);
		UE_LOG(LogTemp, Warning, TEXT("SteadyPelvis : idle pelvis %s"), *IdlePelvis.ToString());
	}

	for (int32 Index = 1; Index + 1 < Args.Num(); Index += 2)
	{
		UAnimSequence* Source = LoadObject<UAnimSequence>(nullptr, *Args[Index]);
		UAnimSequence* Destination = LoadObject<UAnimSequence>(nullptr, *Args[Index + 1]);

		if (!Source || !Destination || !Source->GetDataModel())
		{
			UE_LOG(LogTemp, Warning, TEXT("SteadyPelvis : clip not found : %s or %s"), *Args[Index], *Args[Index + 1]);
			continue;
		}

		TArray<FTransform> Keys;
		Source->GetDataModel()->GetBoneTrackTransforms(Pelvis, Keys);

		TArray<FVector> Positions;
		TArray<FQuat> Rotations;
		TArray<FVector> Scales;

		if (Keys.Num() == 0)
		{
			continue;
		}

		// The hips sit where the reference clip's hips sit on average (position and angle), the same for every clip.
		// Then a strafe left and a strafe right hold the body in exactly the same place, so the gun never slides.
		// "self" : each clip uses its own average.
		UAnimSequence* Reference = bUseOwnAverage ? Source : Idle;
		TArray<FTransform> ReferenceKeys;
		Reference->GetDataModel()->GetBoneTrackTransforms(Pelvis, ReferenceKeys);

		FVector AverageLocation = FVector::ZeroVector;
		const FQuat First = ReferenceKeys[0].GetRotation();
		FVector4 QuatSum(0, 0, 0, 0);

		for (const FTransform& Key : ReferenceKeys)
		{
			AverageLocation += Key.GetLocation();

			FQuat Q = Key.GetRotation();
			if ((Q | First) < 0.0)
			{
				Q = -Q; // same hemisphere, so the average is meaningful
			}
			QuatSum += FVector4(Q.X, Q.Y, Q.Z, Q.W);
		}

		AverageLocation /= ReferenceKeys.Num();

		// The angle is the clip's own average, not the reference's : a strafe turns the hips towards where
		// the legs walk, and forcing another angle twists the legs. The upper body is blended in mesh space,
		// so turning the hips here does not turn the gun.
		const FQuat OwnFirst = Keys[0].GetRotation();
		FVector4 OwnQuatSum(0, 0, 0, 0);

		for (const FTransform& Key : Keys)
		{
			FQuat Q = Key.GetRotation();
			if ((Q | OwnFirst) < 0.0)
			{
				Q = -Q;
			}
			OwnQuatSum += FVector4(Q.X, Q.Y, Q.Z, Q.W);
		}

		FQuat AverageRotation(OwnQuatSum.X, OwnQuatSum.Y, OwnQuatSum.Z, OwnQuatSum.W);
		AverageRotation.Normalize();

		// Every key the same : the hips never move relative to the character, only the legs do.
		// The character still travels, because that is on root.
		for (const FTransform& Key : Keys)
		{
			Positions.Add(AverageLocation);
			Rotations.Add(AverageRotation);
			Scales.Add(Key.GetScale3D());
		}

		if (Keys.Num() > 0)
		{
			UE_LOG(LogTemp, Warning, TEXT("SteadyPelvis : %s first pelvis key %s"), *Source->GetName(), *(Keys[0] * GetRootKey(Source, 0)).ToString());
		}

		IAnimationDataController& Controller = Destination->GetController();
		Controller.OpenBracket(LOCTEXT("SteadyPelvis", "Steady pelvis"));
		const bool bDone = Controller.SetBoneTrackKeys(Pelvis, Positions, Rotations, Scales);
		Controller.CloseBracket();

		Destination->MarkPackageDirty();
		UE_LOG(LogTemp, Warning, TEXT("SteadyPelvis : %s %s (%d keys)"), *Destination->GetName(), bDone ? TEXT("done") : TEXT("FAILED"), Keys.Num());
	}
}

// A bone's transform in component space at one key, walking up its parents
static FTransform GetComponentKey(UAnimSequence* Clip, FName BoneName, int32 KeyIndex)
{
	const USkeleton* Skeleton = Clip->GetSkeleton();
	const IAnimationDataModel* Model = Clip->GetDataModel();

	if (!Skeleton || !Model)
	{
		return FTransform::Identity;
	}

	const FReferenceSkeleton& RefSkeleton = Skeleton->GetReferenceSkeleton();
	int32 BoneIndex = RefSkeleton.FindBoneIndex(BoneName);
	FTransform Result = FTransform::Identity;

	while (BoneIndex != INDEX_NONE)
	{
		const FName Name = RefSkeleton.GetBoneName(BoneIndex);
		FTransform Local = RefSkeleton.GetRefBonePose()[BoneIndex];

		if (Model->IsValidBoneTrackName(Name))
		{
			TArray<FTransform> Keys;
			Model->GetBoneTrackTransforms(Name, Keys);

			if (Keys.Num() > 0)
			{
				Local = Keys[FMath::Clamp(KeyIndex, 0, Keys.Num() - 1)];
			}
		}

		Result = Result * Local;
		BoneIndex = RefSkeleton.GetParentIndex(BoneIndex);
	}

	return Result;
}

// The key where both feet are lowest together : both flat on the ground
static int32 FindBothFeetDownKey(UAnimSequence* Clip)
{
	TArray<FTransform> Keys;
	Clip->GetDataModel()->GetBoneTrackTransforms(TEXT("pelvis"), Keys);

	int32 Best = 0;
	double BestHeight = TNumericLimits<double>::Max();

	for (int32 KeyIndex = 0; KeyIndex < Keys.Num(); ++KeyIndex)
	{
		const double Left = GetComponentKey(Clip, TEXT("foot_l"), KeyIndex).GetLocation().Z;
		const double Right = GetComponentKey(Clip, TEXT("foot_r"), KeyIndex).GetLocation().Z;
		const double Highest = FMath::Max(Left, Right);

		if (Highest < BestHeight)
		{
			BestHeight = Highest;
			Best = KeyIndex;
		}
	}

	return Best;
}

// Skirmish.PelvisInfo <Clip> : prints how much the hips and feet move, to check a clip
static void PelvisInfo(const TArray<FString>& Args)
{
	for (const FString& Path : Args)
	{
		UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, *Path);

		if (!Clip || !Clip->GetDataModel())
		{
			continue;
		}

		TArray<FTransform> Keys;
		Clip->GetDataModel()->GetBoneTrackTransforms(TEXT("pelvis"), Keys);

		FBox PelvisBox(ForceInit);
		FBox RootBox(ForceInit);

		for (int32 KeyIndex = 0; KeyIndex < Keys.Num(); ++KeyIndex)
		{
			PelvisBox += GetComponentKey(Clip, TEXT("pelvis"), KeyIndex).GetLocation();
			RootBox += GetComponentKey(Clip, TEXT("root"), KeyIndex).GetLocation();
		}

		UE_LOG(LogTemp, Warning, TEXT("PelvisInfo : %s keys %d pelvis min %s max %s root min %s max %s feet-down key %d"),
			*Clip->GetName(), Keys.Num(), *PelvisBox.Min.ToString(), *PelvisBox.Max.ToString(), *RootBox.Min.ToString(), *RootBox.Max.ToString(), FindBothFeetDownKey(Clip));
	}
}

static FAutoConsoleCommand PelvisInfoCommand(
	TEXT("Skirmish.PelvisInfo"),
	TEXT("Skirmish.PelvisInfo <Clip> ... : prints the hip and root movement of clips"),
	FConsoleCommandWithArgsDelegate::CreateStatic(&PelvisInfo));

// Skirmish.FreezePose <Source> <Frame> <Destination> : every bone of Destination holds Source's pose at Frame.
// Used to make a crouch idle from a frame of the crouch walk, so both are the same height.
static void FreezePose(const TArray<FString>& Args)
{
	if (Args.Num() < 3)
	{
		UE_LOG(LogTemp, Warning, TEXT("FreezePose : give the source clip, the frame, and the destination clip"));
		return;
	}

	UAnimSequence* Source = LoadObject<UAnimSequence>(nullptr, *Args[0]);
	UAnimSequence* Destination = LoadObject<UAnimSequence>(nullptr, *Args[2]);
	// "feet" : the frame where both feet are flat on the ground
	int32 Frame = FCString::Atoi(*Args[1]);

	if (!Source || !Destination || !Source->GetDataModel() || !Destination->GetDataModel())
	{
		UE_LOG(LogTemp, Warning, TEXT("FreezePose : clip not found"));
		return;
	}

	if (Args[1].Equals(TEXT("feet"), ESearchCase::IgnoreCase))
	{
		Frame = FindBothFeetDownKey(Source);
	}

	TArray<FName> TrackNames;
	Source->GetDataModel()->GetBoneTrackNames(TrackNames);

	IAnimationDataController& Controller = Destination->GetController();
	Controller.OpenBracket(LOCTEXT("FreezePose", "Freeze pose"));

	for (const FName& TrackName : TrackNames)
	{
		TArray<FTransform> Keys;
		Source->GetDataModel()->GetBoneTrackTransforms(TrackName, Keys);

		if (Keys.Num() == 0 || !Destination->GetDataModel()->IsValidBoneTrackName(TrackName))
		{
			continue;
		}

		TArray<FTransform> DestinationKeys;
		Destination->GetDataModel()->GetBoneTrackTransforms(TrackName, DestinationKeys);

		const FTransform Pose = Keys[FMath::Clamp(Frame, 0, Keys.Num() - 1)];
		TArray<FVector> Positions;
		TArray<FQuat> Rotations;
		TArray<FVector> Scales;

		for (int32 Index = 0; Index < DestinationKeys.Num(); ++Index)
		{
			Positions.Add(Pose.GetLocation());
			Rotations.Add(Pose.GetRotation());
			Scales.Add(Pose.GetScale3D());
		}

		Controller.SetBoneTrackKeys(TrackName, Positions, Rotations, Scales);
	}

	Controller.CloseBracket();
	Destination->MarkPackageDirty();
	UE_LOG(LogTemp, Warning, TEXT("FreezePose : %s now holds frame %d of %s"), *Destination->GetName(), Frame, *Source->GetName());
}

// Skirmish.ReplaceInBlendSpace <BlendSpace> <OldClip> <NewClip> : every sample using OldClip uses NewClip instead
static void ReplaceInBlendSpace(const TArray<FString>& Args)
{
	if (Args.Num() < 3)
	{
		UE_LOG(LogTemp, Warning, TEXT("ReplaceInBlendSpace : give the blend space, the old clip and the new clip"));
		return;
	}

	UAnimationAsset* BlendSpace = LoadObject<UAnimationAsset>(nullptr, *Args[0]);
	UAnimationAsset* Old = LoadObject<UAnimationAsset>(nullptr, *Args[1]);
	UAnimationAsset* New = LoadObject<UAnimationAsset>(nullptr, *Args[2]);

	if (!BlendSpace || !Old || !New)
	{
		UE_LOG(LogTemp, Warning, TEXT("ReplaceInBlendSpace : asset not found"));
		return;
	}

	TMap<UAnimationAsset*, UAnimationAsset*> Replacements;
	Replacements.Add(Old, New);

	BlendSpace->Modify();
	BlendSpace->ReplaceReferredAnimations(Replacements);
	BlendSpace->PostEditChange();
	BlendSpace->MarkPackageDirty();
	UE_LOG(LogTemp, Warning, TEXT("ReplaceInBlendSpace : %s now uses %s instead of %s"), *BlendSpace->GetName(), *New->GetName(), *Old->GetName());
}

static FAutoConsoleCommand FreezePoseCommand(
	TEXT("Skirmish.FreezePose"),
	TEXT("Skirmish.FreezePose <Source> <Frame> <Destination> : Destination holds Source's pose at Frame"),
	FConsoleCommandWithArgsDelegate::CreateStatic(&FreezePose));

static FAutoConsoleCommand ReplaceInBlendSpaceCommand(
	TEXT("Skirmish.ReplaceInBlendSpace"),
	TEXT("Skirmish.ReplaceInBlendSpace <BlendSpace> <OldClip> <NewClip>"),
	FConsoleCommandWithArgsDelegate::CreateStatic(&ReplaceInBlendSpace));

static FAutoConsoleCommand SteadyPelvisCommand(
	TEXT("Skirmish.SteadyPelvis"),
	TEXT("Skirmish.SteadyPelvis <Idle> <Source> <Destination> ... : copies Source into Destination without the hip bob and twist"),
	FConsoleCommandWithArgsDelegate::CreateStatic(&SteadyPelvis));

#undef LOCTEXT_NAMESPACE

#endif
