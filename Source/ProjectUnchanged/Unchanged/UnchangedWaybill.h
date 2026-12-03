#pragma once
#include "CoreMinimal.h"
#include "UnchangedDeliverySubsystem.h"
#include "UnchangedTeams.h"
#include "UnchangedFont.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Layout/SBorder.h"
#include "Styling/CoreStyle.h"
namespace UnchangedWaybill
{
inline const FUnchangedDelivery* Find(const UUnchangedDeliverySubsystem* D,FName Id)
{
 if(D)for(const auto& Item:D->GetDeliveries())if(Item.DeliveryId==Id)return &Item;
 return nullptr;
}
inline bool IsOnTablet(const FUnchangedDelivery& Item, int32 Day, const FString& PlayerId)
{
 return Item.Day == Day && !Item.bUnlisted && Item.Status != EUnchangedDeliveryStatus::Pending && Item.AssignedPlayer == PlayerId;
}
inline FString Receiver(const UUnchangedDeliverySubsystem* S,const FUnchangedDelivery& D)
{
 if(D.bLabelErased)return D.LabelNote.Contains(TEXT("뒤바뀐"))?UnchangedTeams::LeaderOf(10):TEXT("________");
 // floor 10: the printed number with the pen's over it
 if(!D.CorrectedDoorId.IsNone())return S->GetDoorLabel(D.DoorId)+TEXT("호  (볼펜으로 ")+S->GetDoorLabel(D.CorrectedDoorId)+TEXT("호)");
 return S->GetDoorLabel(D.DoorId)+TEXT("호");
}
inline FString Sender(const FUnchangedDelivery& D){return D.Sender.IsEmpty()?TEXT("(기재 없음)"):D.Sender;}
inline FString Request(const FUnchangedDelivery& D){return D.bToCounter?TEXT("부재 시 관리실에 맡겨 주세요"):TEXT("—");}
inline FString Handling(const FUnchangedDelivery& D){return D.bHeavy?TEXT("무거움"):D.bFragile?TEXT("취급 주의"):TEXT("—");}
inline FText Body(const UUnchangedDeliverySubsystem* S,const FUnchangedDelivery& D)
{
 return FText::FromString(FString::Printf(TEXT("화물 번호   %s\n\n받는 곳     %s\n\n보내는 이   %s\n\n요청 사항   %s\n\n취급 표시   %s"),*D.CargoId.ToString(),*Receiver(S,D),*Sender(D),*Request(D),*Handling(D)));
}
inline TSharedRef<SWidget> Label(const UUnchangedDeliverySubsystem* S,const FUnchangedDelivery& D)
{
 const FLinearColor Ink(.015f,.015f,.012f,1.f);
 auto Text=[&](const FString& T,int32 Size,bool Bold=false)->TSharedRef<SWidget>
 {return SNew(STextBlock).Text(FText::FromString(T)).Font(UnchangedFont::Get(Bold?TEXT("Bold"):TEXT("Regular"),Size)).ColorAndOpacity(Ink).AutoWrapText(true);};
 return SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("NoBrush")).Padding(24)
 [SNew(SVerticalBox)
 +SVerticalBox::Slot().AutoHeight()[Text(TEXT("화물 번호  ")+D.CargoId.ToString(),26)]
 +SVerticalBox::Slot().AutoHeight().Padding(0,12)[Text(Receiver(S,D),72,true)]
 +SVerticalBox::Slot().AutoHeight().Padding(0,8)[Text(TEXT("보내는 이  ")+Sender(D),34)]
 +SVerticalBox::Slot().AutoHeight().Padding(0,8)[Text(TEXT("요청  ")+Request(D),28)]
 +SVerticalBox::Slot().AutoHeight().Padding(0,6)[Text(Handling(D),28)]];
}
}
