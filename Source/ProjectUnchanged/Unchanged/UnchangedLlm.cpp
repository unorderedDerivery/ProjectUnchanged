// ProjectUnchanged - local LLM slot filling (Ollama backend)

#include "UnchangedLlm.h"
#include "HAL/IConsoleManager.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "ProjectUnchanged.h"

namespace
{
	TAutoConsoleVariable<bool> CVarEnabled(TEXT("Unchanged.Llm.Enabled"), true,
		TEXT("Fill notebook slots from the sentence with the local LLM. Off: the player picks every slot."));

	TAutoConsoleVariable<FString> CVarUrl(TEXT("Unchanged.Llm.Url"), TEXT("http://localhost:11434/api/chat"),
		TEXT("Chat endpoint of the local LLM server"));

	TAutoConsoleVariable<FString> CVarModel(TEXT("Unchanged.Llm.Model"), TEXT("gemma4:e2b-it-q4_K_M"),
		TEXT("Model name on the local LLM server"));

	// thinking on: 21/21 on the validation set, ~2 s on GPU; off: 19/21, under 1 s (Docs/측정/로컬LLM_평가_진행상태.md 5-4)
	TAutoConsoleVariable<bool> CVarThink(TEXT("Unchanged.Llm.Think"), true,
		TEXT("Let the model think before filling slots: more accurate, slower"));

	constexpr float RequestTimeoutSeconds = 60.0f;

	// same prompt as Tools/llm_eval/testset_v3.json (parseSystem); change both together and re-run the eval
	const TCHAR* ParseSystemPrompt =
		TEXT("너는 배송 탐사 게임에서 플레이어가 쓴 가설 문장을 정해진 칸으로 옮기는 도우미다. 판단하거나 평가하지 말고, 문장에 적힌 내용만 옮긴다.\n")
		TEXT("칸 설명:\n")
		TEXT("- type: '조건결과' = 어떤 조건이면 어떤 결과가 난다는 주장. '필수조건' = 그 조건을 지켜야만 안전하다(지키지 않으면 피해)는 주장. '불분명' = 무엇을 주장하는지 알 수 없음.\n")
		TEXT("- rooms: 문장에 나온 호실 번호 목록(예: \"501\"). 없으면 빈 목록.\n")
		TEXT("- knock: 노크 횟수. '노크하지 않고', '노크 없이', '두드리지 않으면'은 0. 언급이 없으면 -1.\n")
		TEXT("- light: 문 아래 불빛. '있음', '없음', 언급 없으면 '모름'.\n")
		TEXT("- answer: 안쪽 대답. '없음', '계속'(대답이 계속 들림), '그침'(대답이 그친 뒤), 언급 없으면 '모름'.\n")
		TEXT("- gaze: 동료가 보고 있는지. '있음', '없음', 언급 없으면 '모름'.\n")
		TEXT("- predicted: 주장하는 결과. '안전'(배송됨, 피해 없음, 괜찮다, 해도 된다) 또는 '피해'(위험하다, 다친다, 끌려간다). 알 수 없으면 '모름'.\n")
		TEXT("다른 층 이야기는 근거로만 쓰인 것이면 무시하고, 검토 대상 층에 대한 주장만 옮긴다.\n")
		TEXT("예시 (검토 대상 층 5층):\n")
		TEXT("- '5층에서는 벨을 누르지 않고 노크를 한 번 하면 괜찮다.' -> type 조건결과, knock 1, predicted 안전, 나머지 모름/-1/빈 목록\n")
		TEXT("- '502호는 불빛이 있을 때 두면 다친다.' -> type 조건결과, rooms [\"502\"], light 있음, predicted 피해\n")
		TEXT("- '5층에서는 노크를 세 번 해야만 무사하다.' -> type 필수조건, knock 3, predicted 안전");

	TSharedRef<FJsonObject> EnumProperty(std::initializer_list<const TCHAR*> Values)
	{
		TArray<TSharedPtr<FJsonValue>> Enum;
		for (const TCHAR* V : Values)
		{
			Enum.Add(MakeShared<FJsonValueString>(V));
		}
		TSharedRef<FJsonObject> Prop = MakeShared<FJsonObject>();
		Prop->SetStringField(TEXT("type"), TEXT("string"));
		Prop->SetArrayField(TEXT("enum"), Enum);
		return Prop;
	}

	/** The server is forced to answer in this shape, which is why the eval saw no broken JSON */
	TSharedRef<FJsonObject> MakeSlotSchema()
	{
		TSharedRef<FJsonObject> Rooms = MakeShared<FJsonObject>();
		Rooms->SetStringField(TEXT("type"), TEXT("array"));
		TSharedRef<FJsonObject> RoomItem = MakeShared<FJsonObject>();
		RoomItem->SetStringField(TEXT("type"), TEXT("string"));
		Rooms->SetObjectField(TEXT("items"), RoomItem);

		TSharedRef<FJsonObject> Knock = MakeShared<FJsonObject>();
		Knock->SetStringField(TEXT("type"), TEXT("integer"));

		TSharedRef<FJsonObject> Props = MakeShared<FJsonObject>();
		Props->SetObjectField(TEXT("type"), EnumProperty({ TEXT("조건결과"), TEXT("필수조건"), TEXT("불분명") }));
		Props->SetObjectField(TEXT("rooms"), Rooms);
		Props->SetObjectField(TEXT("knock"), Knock);
		Props->SetObjectField(TEXT("light"), EnumProperty({ TEXT("있음"), TEXT("없음"), TEXT("모름") }));
		Props->SetObjectField(TEXT("answer"), EnumProperty({ TEXT("없음"), TEXT("계속"), TEXT("그침"), TEXT("모름") }));
		Props->SetObjectField(TEXT("gaze"), EnumProperty({ TEXT("있음"), TEXT("없음"), TEXT("모름") }));
		Props->SetObjectField(TEXT("predicted"), EnumProperty({ TEXT("안전"), TEXT("피해"), TEXT("모름") }));

		TArray<TSharedPtr<FJsonValue>> Required;
		for (const TCHAR* Key : { TEXT("type"), TEXT("rooms"), TEXT("knock"), TEXT("light"), TEXT("answer"), TEXT("gaze"), TEXT("predicted") })
		{
			Required.Add(MakeShared<FJsonValueString>(Key));
		}

		TSharedRef<FJsonObject> Schema = MakeShared<FJsonObject>();
		Schema->SetStringField(TEXT("type"), TEXT("object"));
		Schema->SetObjectField(TEXT("properties"), Props);
		Schema->SetArrayField(TEXT("required"), Required);
		return Schema;
	}

	TSharedRef<FJsonObject> MakeMessage(const TCHAR* Role, const FString& Content)
	{
		TSharedRef<FJsonObject> Message = MakeShared<FJsonObject>();
		Message->SetStringField(TEXT("role"), Role);
		Message->SetStringField(TEXT("content"), Content);
		return Message;
	}

	/** Ollama /api/chat body. Sampling matches the eval: deterministic, same seed. */
	FString MakeChatBody(const TArray<TSharedPtr<FJsonValue>>& Messages, bool bWithSchema)
	{
		TSharedRef<FJsonObject> Options = MakeShared<FJsonObject>();
		Options->SetNumberField(TEXT("temperature"), 0);
		Options->SetNumberField(TEXT("seed"), 1);
		Options->SetNumberField(TEXT("num_ctx"), 4096);
		Options->SetNumberField(TEXT("num_predict"), 1500);

		TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
		Body->SetStringField(TEXT("model"), CVarModel.GetValueOnGameThread());
		Body->SetBoolField(TEXT("stream"), false);
		Body->SetBoolField(TEXT("think"), CVarThink.GetValueOnGameThread());
		// keep the model loaded through a play session
		Body->SetStringField(TEXT("keep_alive"), TEXT("30m"));
		Body->SetObjectField(TEXT("options"), Options);
		Body->SetArrayField(TEXT("messages"), Messages);
		if (bWithSchema)
		{
			Body->SetObjectField(TEXT("format"), MakeSlotSchema());
		}

		FString Out;
		const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Out);
		FJsonSerializer::Serialize(Body, Writer);
		return Out;
	}

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> MakeRequest(const FString& Body)
	{
		TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
		Request->SetURL(CVarUrl.GetValueOnGameThread());
		Request->SetVerb(TEXT("POST"));
		Request->SetHeader(TEXT("Content-Type"), TEXT("application/json; charset=utf-8"));
		Request->SetContentAsString(Body);
		Request->SetTimeout(RequestTimeoutSeconds);
		return Request;
	}

	EUnchangedSlot ReadYesNo(const FString& Value)
	{
		return Value == TEXT("있음") ? EUnchangedSlot::Yes : Value == TEXT("없음") ? EUnchangedSlot::No : EUnchangedSlot::Unspecified;
	}
}

namespace UnchangedLlm
{
	bool IsEnabled()
	{
		return CVarEnabled.GetValueOnGameThread();
	}

	bool ParseSlotsJson(const FString& Json, FUnchangedHypothesis& OutSlots)
	{
		TSharedPtr<FJsonObject> Root;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root) || !Root.IsValid())
		{
			return false;
		}

		FString Type, Light, Answer, Gaze, Predicted;
		int32 Knock = -1;
		const TArray<TSharedPtr<FJsonValue>>* Rooms = nullptr;
		if (!Root->TryGetStringField(TEXT("type"), Type) || !Root->TryGetNumberField(TEXT("knock"), Knock)
			|| !Root->TryGetStringField(TEXT("light"), Light) || !Root->TryGetStringField(TEXT("answer"), Answer)
			|| !Root->TryGetStringField(TEXT("gaze"), Gaze) || !Root->TryGetStringField(TEXT("predicted"), Predicted)
			|| !Root->TryGetArrayField(TEXT("rooms"), Rooms))
		{
			return false;
		}

		FUnchangedHypothesis Slots;
		Slots.Claim = Type == TEXT("조건결과") ? EUnchangedClaim::ConditionLeadsTo
			: Type == TEXT("필수조건") ? EUnchangedClaim::OnlySafeIf
			: EUnchangedClaim::Unclear;
		// the review drops floors written as rooms ("2층") and strips "호"
		for (const TSharedPtr<FJsonValue>& Room : *Rooms)
		{
			FString Label;
			if (Room.IsValid() && Room->TryGetString(Label) && !Label.IsEmpty())
			{
				Slots.RoomLabels.Add(Label);
			}
		}
		Slots.KnockCount = Knock >= 0 ? Knock : -1;
		Slots.DoorLit = ReadYesNo(Light);
		Slots.WatchedByPartner = ReadYesNo(Gaze);
		Slots.Reply = Answer == TEXT("없음") ? EUnchangedReplySlot::None
			: Answer == TEXT("계속") ? EUnchangedReplySlot::Ongoing
			: Answer == TEXT("그침") ? EUnchangedReplySlot::Ended
			: EUnchangedReplySlot::Unspecified;
		Slots.Predicted = Predicted == TEXT("안전") ? EUnchangedOutcome::Delivered
			: Predicted == TEXT("피해") ? EUnchangedOutcome::Harmed
			: EUnchangedOutcome::Unknown;

		OutSlots = Slots;
		return true;
	}

	void FillSlots(const FString& Sentence, int32 FloorNumber, FOnSlotsFilled OnDone)
	{
		const FString User = FString::Printf(TEXT("검토 대상 층: %d층\n가설: %s\n\nJSON으로만 답하라."), FloorNumber, *Sentence);
		const TArray<TSharedPtr<FJsonValue>> Messages = {
			MakeShared<FJsonValueObject>(MakeMessage(TEXT("system"), ParseSystemPrompt)),
			MakeShared<FJsonValueObject>(MakeMessage(TEXT("user"), User))
		};

		TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = MakeRequest(MakeChatBody(Messages, true));
		const double StartTime = FPlatformTime::Seconds();
		Request->OnProcessRequestComplete().BindLambda([OnDone, Sentence, StartTime](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected)
		{
			FUnchangedHypothesis Slots;
			if (!bConnected || !Response.IsValid())
			{
				OnDone(false, Slots, TEXT("no response from the local LLM server"));
				return;
			}
			if (!EHttpResponseCodes::IsOk(Response->GetResponseCode()))
			{
				OnDone(false, Slots, FString::Printf(TEXT("HTTP %d: %s"), Response->GetResponseCode(), *Response->GetContentAsString().Left(200)));
				return;
			}

			TSharedPtr<FJsonObject> Root;
			const TSharedPtr<FJsonObject>* Message = nullptr;
			FString Content;
			const bool bShaped = FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Response->GetContentAsString()), Root) && Root.IsValid()
				&& Root->TryGetObjectField(TEXT("message"), Message) && (*Message)->TryGetStringField(TEXT("content"), Content);
			if (!bShaped || !ParseSlotsJson(Content, Slots))
			{
				OnDone(false, Slots, FString::Printf(TEXT("unexpected answer: %s"), *Content.Left(200)));
				return;
			}

			UE_LOG(LogProjectUnchanged, Log, TEXT("LLM slots for \"%s\" in %.1fs: %s"), *Sentence, FPlatformTime::Seconds() - StartTime,
				*UnchangedReview::DescribeHypothesis(Slots).ToString());
			OnDone(true, Slots, FString());
		});
		Request->ProcessRequest();
	}

	void WarmUp()
	{
		const TArray<TSharedPtr<FJsonValue>> Messages = { MakeShared<FJsonValueObject>(MakeMessage(TEXT("user"), TEXT("준비"))) };
		TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = MakeRequest(MakeChatBody(Messages, false));
		Request->OnProcessRequestComplete().BindLambda([](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected)
		{
			if (!bConnected || !Response.IsValid() || !EHttpResponseCodes::IsOk(Response->GetResponseCode()))
			{
				UE_LOG(LogProjectUnchanged, Warning, TEXT("Local LLM is not reachable at %s; the notebook falls back to picking slots by hand"),
					*CVarUrl.GetValueOnGameThread());
			}
		});
		Request->ProcessRequest();
	}
}
