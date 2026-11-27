// ProjectUnchanged - asset making that only the editor does, called from Python (Tools/fx)

#include "UnchangedEditorTools.h"
#include "ProjectUnchanged.h"

#if WITH_EDITOR
#include "NiagaraSystem.h"
#include "NiagaraEmitter.h"
#include "NiagaraEditorUtilities.h"
#include "NiagaraSystemFactoryNew.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraSpriteRendererProperties.h"
#include "Materials/MaterialInterface.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"
#endif

bool UUnchangedEditorTools::MakeSystemFromEmitter(const FString& PackagePath, const FString& EmitterPath, const FString& SpriteMaterialPath)
{
#if WITH_EDITOR
	UNiagaraEmitter* Emitter = LoadObject<UNiagaraEmitter>(nullptr, *EmitterPath);
	if (!Emitter)
	{
		UE_LOG(LogProjectUnchanged, Error, TEXT("MakeSystemFromEmitter: no emitter at %s"), *EmitterPath);
		return false;
	}
	const FString Name = FPackageName::GetLongPackageAssetName(PackagePath);
	UPackage* Package = CreatePackage(*PackagePath);
	Package->FullyLoad();
	if (UNiagaraSystem* Old = FindObject<UNiagaraSystem>(Package, *Name))
	{
		Old->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
	}
	UNiagaraSystem* System = NewObject<UNiagaraSystem>(Package, *Name, RF_Public | RF_Standalone);
	UNiagaraSystemFactoryNew::InitializeSystem(System, true);
	FNiagaraEditorUtilities::AddEmitterToSystem(*System, *Emitter, Emitter->GetExposedVersion().VersionGuid);
	if (!SpriteMaterialPath.IsEmpty())
	{
		UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, *SpriteMaterialPath);
		if (!Material)
		{
			UE_LOG(LogProjectUnchanged, Error, TEXT("MakeSystemFromEmitter: no material at %s"), *SpriteMaterialPath);
			return false;
		}
		for (const FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
		{
			if (FVersionedNiagaraEmitterData* Data = Handle.GetEmitterData())
			{
				for (UNiagaraRendererProperties* Renderer : Data->GetRenderers())
				{
					if (UNiagaraSpriteRendererProperties* Sprite = Cast<UNiagaraSpriteRendererProperties>(Renderer))
					{
						Sprite->Material = Material;
					}
				}
			}
		}
	}
	System->RequestCompile(false);
	System->WaitForCompilationComplete();
	FAssetRegistryModule::AssetCreated(System);
	Package->MarkPackageDirty();

	const FString File = FPackageName::LongPackageNameToFilename(PackagePath, FPackageName::GetAssetPackageExtension());
	FSavePackageArgs Args;
	Args.TopLevelFlags = RF_Public | RF_Standalone;
	if (!UPackage::SavePackage(Package, System, *File, Args))
	{
		UE_LOG(LogProjectUnchanged, Error, TEXT("MakeSystemFromEmitter: could not save %s"), *File);
		return false;
	}
	UE_LOG(LogProjectUnchanged, Display, TEXT("MakeSystemFromEmitter: saved %s from %s"), *File, *EmitterPath);
	return true;
#else
	return false;
#endif
}
