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

	TAutoConsoleVariable<FString> CVarUrl(TEXT("Unchanged.Llm.Url"), TEXT("http://127.0.0.1:11434/api/chat"),
		TEXT("Chat endpoint of the local LLM server"));

	TAutoConsoleVariable<FString> CVarModel(TEXT("Unchanged.Llm.Model"), TEXT("gemma4:e4b-it-q4_K_M"),
		TEXT("Model name on the local LLM server"));

	// thinking gained nothing on 60 sentences with right slots and took six times as long (Docs/측정/로컬LLM_평가_진행상태.md 5-6)
	TAutoConsoleVariable<bool> CVarThink(TEXT("Unchanged.Llm.Think"), false,
		TEXT("Let the model think before filling slots: more accurate, slower"));

	// A single reading takes the wrong side of the right condition for about one sentence in fifteen ("종이 넘기는
	// 소리가 날 때" as the sound having stopped). Asked only about the side, the model is wrong about as often, on other
	// sentences; two of three is right more often than any one (Docs/측정/로컬LLM_평가_진행상태.md 5-24)
	TAutoConsoleVariable<bool> CVarSideVotes(TEXT("Unchanged.Llm.SideVotes"), true,
		TEXT("Ask twice more which side of the picked condition a sentence speaks of, and take what two of the three readings say"));

	constexpr float RequestTimeoutSeconds = 60.0f;

	// the same text as SIDE and SIDE_EXAMPLES in Tools/llm_eval/run_eval_v5.py: change both together
	const TCHAR* SidePrompt =
		TEXT("배송원의 수첩에 적힌 문장 하나를 읽고, 그 문장이 말하는 상황이 '가'와 '나' 가운데 어느 쪽인지 고른다.\n")
		TEXT("- 화물을 두거나 움직이는 그 순간의 상황을 고른다. 결과가 좋은지 나쁜지에 맞춰 고르지 않는다.\n")
		TEXT("- '~할 때', '~하는 동안', '~하는데', '~인 집'은 아직 그런 쪽이다.\n")
		TEXT("- '~한 뒤에', '~이 멎으면', '~이 끝나면', '~할 때까지 기다렸다가'는 그것이 끝난 쪽이다. 기다리라는 문장은 기다린 뒤의 상황이다.\n")
		TEXT("- '~하지 마', '~하면 안 된다'처럼 하지 말라는 문장은 하지 말라는 그 일을 한 쪽이다.\n")
		TEXT("- '~하지 않은', '~이 아닌', '~하고 있지 않을 때'처럼 부정해서 적은 문장은 적힌 것의 반대쪽이다.\n")
		TEXT("JSON으로만 답한다.");
	const TCHAR* SideExamples =
		TEXT("\n예 (가: 비가 오는 중 / 나: 비가 그침):\n")
		TEXT("'비가 올 때 두면 다친다', '비가 오는데 그냥 두었다가 다쳤다' -> 가\n")
		TEXT("'비가 올 때는 그칠 때까지 들고 기다려야 한다', '비가 그친 뒤에 두면 괜찮다' -> 나\n")
		TEXT("'비가 그치지 않았을 때 두면 다친다' -> 가\n")
		TEXT("예 (가: 비를 맞음 / 나: 비를 피함):\n")
		TEXT("'비 맞지 마', '비를 맞으면 안 된다' -> 가\n")
		TEXT("'비를 피하면 무사하다' -> 나");

	// same text as Tools/llm_eval/parse_prompt_v2.txt; change both together and re-run run_eval_slots.ps1
	const TCHAR* ParseSystemPrompt =
		TEXT("너는 배송 탐사 게임에서 플레이어가 쓴 가설 문장을 정해진 칸으로 옮기는 도우미다. 판단하거나 평가하지 말고, 문장에 적힌 내용만 옮긴다.\n")
		TEXT("칸 설명:\n")
		TEXT("- type: '조건결과' = 어떤 조건이면 어떤 결과가 난다는 주장. 기본값이다. '필수조건' = '~해야만', '~해야 한다', '꼭'처럼 그 조건을 지키지 않으면 피해라는 주장. '불분명' = 무엇을 주장하는지 알 수 없음. '~일 것이다', '~인 것 같다'처럼 추측하는 말투여도 조건과 결과가 있으면 불분명이 아니다. '~하면 안전하다', '~이면 괜찮다', '~하면 피해를 입는다'는 모두 조건결과다. '~할 경우 ~해야 한다'처럼 적용되는 경우가 정해진 문장도 조건결과다.\n")
		TEXT("- rooms: 문장에 나온 호실 번호 목록(예: \"501\"). 없으면 빈 목록.\n")
		TEXT("- knock: 플레이어가 하는 노크의 횟수. '노크하지 않고', '노크 없이', '두드리지 않으면'은 0. '노크 후'처럼 횟수가 없으면 -1. 문장에 노크나 두드린다는 말이 없으면 반드시 -1이다. 불빛이나 소리 이야기는 노크가 아니다.\n")
		TEXT("- light: 화물을 두는 순간 문 아래 불빛. '있음', '없음', 언급 없으면 '모름'.\n")
		TEXT("- answer: 화물을 두는 순간 문 안쪽에서 나는 소리. 대답, 답음, 두드리는 소리, 안에서 나는 소리가 모두 이것이다. '없음', '계속', '그침', 언급 없으면 '모름'.\n")
		TEXT("- gaze: 동료가 보고 있는지. '있음', '없음', 언급 없으면 '모름'.\n")
		TEXT("- predicted: 주장하는 결과. '안전'(배송됨, 피해 없음, 괜찮다, 해도 된다, ~해야 한다) 또는 '피해'(위험하다, 다친다, 끌려간다, 안 된다). 알 수 없으면 '모름'.\n")
		TEXT("light와 answer는 문장 앞부분의 상태가 아니라 화물을 두는 순간의 상태를 적는다:\n")
		TEXT("- 무언가 끝나거나 사라지는 것을 기다리거나 그 뒤에 두면, 끝난 뒤의 상태다. 불이면 light 없음, 소리면 answer 그침. ('~될 때까지 기다렸다가', '~한 뒤에', '~하고 나서', '~하고 난 후', '~하면 둔다' 모두 해당)\n")
		TEXT("- 끝나기 전에 두면, 아직 끝나지 않은 상태다. 불이면 light 있음, 소리면 answer 계속. ('~하기 전에')\n")
		TEXT("다른 층 이야기는 근거로만 쓰인 것이면 무시하고, 검토 대상 층에 대한 주장만 옮긴다.\n")
		TEXT("예시 (검토 대상 층 5층):\n")
		TEXT("- '5층에서는 벨을 누르지 않고 노크를 한 번 하면 괜찮다.' -> type 조건결과, knock 1, predicted 안전, 나머지 모름/-1/빈 목록\n")
		TEXT("- '502호는 불빛이 있을 때 두면 다친다.' -> type 조건결과, rooms [\"502\"], knock -1, light 있음, predicted 피해\n")
		TEXT("- '5층에서는 노크를 세 번 해야만 무사하다.' -> type 필수조건, knock 3, predicted 안전\n")
		TEXT("- '노크했을 때 안에서 소리가 나면 그 소리가 끝난 다음에 둬야 한다.' -> type 조건결과, knock -1, answer 그침, predicted 안전\n")
		TEXT("- '안쪽이 두드리는 중에 내려놓으면 위험하다.' -> type 조건결과, knock -1, answer 계속, predicted 피해\n")
		TEXT("- '불이 켜져 있으면 꺼지길 기다렸다 둬야 한다.' -> type 조건결과, knock -1, light 없음, predicted 안전\n")
		TEXT("- '소리가 멈추기 전에 두면 다친다.' -> type 조건결과, knock -1, answer 계속, predicted 피해\n")
		TEXT("- '6층 일을 보면 5층도 불빛이 있어도 무사할 것 같다.' -> type 조건결과, knock -1, light 있음, predicted 안전");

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
	/** Floor the sentence being read is about: only that floor's conditions are offered to the model */
	int32 SchemaFloor = 0;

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

		// one more condition from the later floors. The model picks a phrase, said as so or as not so:
		// asked for a name and a yes or no apart, it got the yes or no wrong one time in six
		TArray<TSharedPtr<FJsonValue>> ExtraNames;
		ExtraNames.Add(MakeShared<FJsonValueString>(TEXT("없음")));
		for (const UnchangedReview::FCondition& Condition : UnchangedReview::GetConditions())
		{
			if (Condition.IsOnFloor(SchemaFloor))
			{
				ExtraNames.Add(MakeShared<FJsonValueString>(Condition.Yes));
				ExtraNames.Add(MakeShared<FJsonValueString>(Condition.No));
			}
		}
		TSharedRef<FJsonObject> Extra = MakeShared<FJsonObject>();
		Extra->SetStringField(TEXT("type"), TEXT("string"));
		Extra->SetArrayField(TEXT("enum"), ExtraNames);
		Props->SetObjectField(TEXT("extra"), Extra);

		TSharedRef<FJsonObject> Keywords = MakeShared<FJsonObject>();
		Keywords->SetStringField(TEXT("type"), TEXT("array"));
		TSharedRef<FJsonObject> KeywordItem = MakeShared<FJsonObject>();
		KeywordItem->SetStringField(TEXT("type"), TEXT("string"));
		Keywords->SetObjectField(TEXT("items"), KeywordItem);
		Props->SetObjectField(TEXT("keywords"), Keywords);

		TArray<TSharedPtr<FJsonValue>> Required;
		for (const TCHAR* Key : { TEXT("type"), TEXT("rooms"), TEXT("knock"), TEXT("light"), TEXT("answer"), TEXT("gaze"), TEXT("predicted"), TEXT("extra"), TEXT("keywords") })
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
	FString MakeChatBody(const TArray<TSharedPtr<FJsonValue>>& Messages, bool bWithSchema, const TSharedPtr<FJsonObject>& OtherShape = nullptr)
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
		else if (OtherShape.IsValid())
		{
			Body->SetObjectField(TEXT("format"), OtherShape);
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

	/** The content of a chat answer: the model's own JSON, as text */
	bool ReadContent(const FHttpResponsePtr& Response, bool bConnected, FString& OutContent)
	{
		TSharedPtr<FJsonObject> Root;
		const TSharedPtr<FJsonObject>* Message = nullptr;
		return bConnected && Response.IsValid() && EHttpResponseCodes::IsOk(Response->GetResponseCode())
			&& FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Response->GetContentAsString()), Root) && Root.IsValid()
			&& Root->TryGetObjectField(TEXT("message"), Message) && (*Message)->TryGetStringField(TEXT("content"), OutContent);
	}

	/** The second question: of the condition the first reading picked, which side? "가" is the condition being so */
	FString MakeSideBody(const FString& Sentence, const UnchangedReview::FCondition& Condition, bool bExamples)
	{
		TSharedRef<FJsonObject> Props = MakeShared<FJsonObject>();
		Props->SetObjectField(TEXT("side"), EnumProperty({ TEXT("가"), TEXT("나") }));
		TSharedRef<FJsonObject> Shape = MakeShared<FJsonObject>();
		Shape->SetStringField(TEXT("type"), TEXT("object"));
		Shape->SetObjectField(TEXT("properties"), Props);
		Shape->SetArrayField(TEXT("required"), { MakeShared<FJsonValueString>(TEXT("side")) });

		const TArray<TSharedPtr<FJsonValue>> Messages = {
			MakeShared<FJsonValueObject>(MakeMessage(TEXT("system"), FString(SidePrompt) + (bExamples ? SideExamples : TEXT("")))),
			MakeShared<FJsonValueObject>(MakeMessage(TEXT("user"), FString::Printf(TEXT("문장: %s\n가: %s\n나: %s"), *Sentence, Condition.Yes, Condition.No)))
		};
		return MakeChatBody(Messages, false, Shape);
	}

	struct FSideVote
	{
		FUnchangedHypothesis Slots;
		int32 Waiting = 2;
		int32 Answered = 0;
		int32 SaidSo = 0;
	};

	/**
	 * Asks the second question twice (plain, and with examples) and hands on the reading with the side two of the three
	 * say. A question that got no answer is no vote: the first reading stands as it was
	 */
	void AskSides(const FString& Sentence, const UnchangedReview::FCondition& Condition, const FUnchangedHypothesis& Slots,
		TFunction<void(FUnchangedHypothesis&)> Finish)
	{
		TSharedRef<FSideVote> Vote = MakeShared<FSideVote>();
		Vote->Slots = Slots;
		const FName Key(Condition.Key);
		for (const bool bExamples : { false, true })
		{
			TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = MakeRequest(MakeSideBody(Sentence, Condition, bExamples));
			Request->OnProcessRequestComplete().BindLambda([Vote, Finish, Key, Sentence](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected)
			{
				FString Content, Side;
				TSharedPtr<FJsonObject> Answer;
				if (ReadContent(Response, bConnected, Content) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Content), Answer) && Answer.IsValid()
					&& Answer->TryGetStringField(TEXT("side"), Side))
				{
					++Vote->Answered;
					Vote->SaidSo += Side == TEXT("가") ? 1 : 0;
				}
				if (--Vote->Waiting > 0)
				{
					return;
				}
				if (bool* bSo = Vote->Slots.Flags.Find(Key); bSo && Vote->Answered == 2)
				{
					const bool bVoted = Vote->SaidSo + (*bSo ? 1 : 0) >= 2;
					if (bVoted != *bSo)
					{
						UE_LOG(LogProjectUnchanged, Log, TEXT("LLM side of %s for \"%s\": first read as %s, two of three say %s"), *Key.ToString(), *Sentence,
							*bSo ? TEXT("so") : TEXT("not so"), bVoted ? TEXT("so") : TEXT("not so"));
						*bSo = bVoted;
					}
				}
				Finish(Vote->Slots);
			});
			Request->ProcessRequest();
		}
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
		TArray<FString> RoomLabels;
		for (const TSharedPtr<FJsonValue>& Room : *Rooms)
		{
			FString Label;
			if (Room.IsValid() && Room->TryGetString(Label))
			{
				RoomLabels.Add(Label);
			}
		}
		// the player sees these on the chips, so they are cleaned here and not only at review time
		Slots.RoomLabels = UnchangedReview::CleanRoomLabels(RoomLabels);
		// below zero is "no count": whether the sentence speaks of knocking at all is settled by KnockedHoweverOften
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

		// the later floors' condition and the search words are extras: a reply without them is still a reply
		FString Extra;
		if (Root->TryGetStringField(TEXT("extra"), Extra))
		{
			for (const UnchangedReview::FCondition& Condition : UnchangedReview::GetConditions())
			{
				if (Extra != Condition.Yes && Extra != Condition.No)
				{
					continue;
				}
				Slots.Flags.Add(Condition.Key, Extra == Condition.Yes);

				// "the light went out", "under the door" and "the sound stopped" also read like floor 2's door light and reply.
				// A sentence about one of the later floors' conditions is not about those two, whatever the model put there;
				// whoever means both can still set them by hand
				Slots.DoorLit = EUnchangedSlot::Unspecified;
				Slots.Reply = EUnchangedReplySlot::Unspecified;
			}
		}
		const TArray<TSharedPtr<FJsonValue>>* Keywords = nullptr;
		if (Root->TryGetArrayField(TEXT("keywords"), Keywords))
		{
			for (const TSharedPtr<FJsonValue>& Word : *Keywords)
			{
				FString Text;
				if (Word.IsValid() && Word->TryGetString(Text) && Text.Len() >= 2 && Slots.Keywords.Num() < 4)
				{
					Slots.Keywords.Add(Text);
				}
			}
		}

		OutSlots = Slots;
		return true;
	}

	/** The part of the instructions that grew with the later floors; kept apart so the evaluated prompt above stays as it was measured */
	FString MakeExtraPrompt(int32 FloorNumber)
	{
		FString Names;
		for (const UnchangedReview::FCondition& Condition : UnchangedReview::GetConditions())
		{
			if (Condition.IsOnFloor(FloorNumber))
			{
				Names += FString::Printf(TEXT("%s'%s', '%s'"), Names.IsEmpty() ? TEXT("") : TEXT(", "), Condition.Yes, Condition.No);
			}
		}
		const TCHAR* Keywords = TEXT("- keywords: 문장에서 찾아볼 만한 낱말을 조사 없이 최대 세 개. 예: '신발 얘기가 어디 있었지' -> [\"신발\"].");
		if (Names.IsEmpty())
		{
			return FString::Printf(TEXT("\n추가 칸:\n- extra: 항상 '없음'.\n%s"), Keywords);
		}
		return FString::Printf(
			TEXT("\n추가 칸:\n")
			TEXT("- extra: 문장이 말하는 상황과 뜻이 같은 것을 다음에서 하나 고른다. 해당하는 것이 없으면 '없음'. %s.\n")
			TEXT("  문장의 상황 그대로 고른다. '~한 뒤', '~이 멎으면', '~이 없을 때'는 그 조건이 끝난 쪽을 고른다.\n")
			TEXT("  결과가 안전인지 피해인지에 맞춰 고르지 않는다. 'A인 동안 B하면 무사하다'는 A인 쪽을 고르고 predicted 안전이다.\n")
			TEXT("  기다리라는 문장은 기다린 뒤의 상황을 고른다. 고를 것이 '비가 오는 중', '비가 그침'이라면:\n")
			TEXT("  '비가 올 때는 그칠 때까지 들고 있어야 한다' -> extra '비가 그침', predicted 안전\n")
			TEXT("  '비가 내릴 때는 끝날 때까지 상자를 들고 기다려야 한다' -> extra '비가 그침', predicted 안전\n")
			TEXT("  기다리라는 말이 없으면 문장에 적힌 상황 그대로다:\n")
			TEXT("  '비가 오는 동안 두면 다친다', '비가 올 때 두었다가 다쳤다' -> extra '비가 오는 중', predicted 피해\n")
			TEXT("  '비가 오는 동안 가만히 있으면 무사하다' -> extra '비가 오는 중', predicted 안전\n")
			TEXT("  light는 문 아래 틈으로 새는 불빛만이다. 복도 불, 정전, 문 위의 등은 light가 아니라 extra다. answer는 노크에 대한 대답만이다. 종이 넘기는 소리는 answer가 아니라 extra다.\n")
			TEXT("  문이나 문 아래를 말하지 않고 '어두울 때', '어둠 속에서', '깜깜할 때', '불이 꺼지면', '불이 나가면'이라고만 하면 문 아래 불빛이 아니라 복도 불 이야기다. light는 '모름'으로 두고, 고를 것에 복도 불이 나간 쪽이 있으면 extra로 그것을 고른다.\n")
			TEXT("  '어두울 때 사진을 찍으면 안 된다', '어둠 속에서 움직이면 다친다' -> light 모름, extra는 복도 불이 나간 쪽, predicted 피해\n")
			// without these, the light under a door is read as the corridor's, and a sentence that forbids as the thing not done
			TEXT("  '문 아래', '문 밑', '문틈'의 불이라고 적혀 있으면 복도 불이 아니라 light다. extra는 '없음'으로 둔다: '문 아래 불이 꺼진 뒤에 두면 괜찮다' -> light 없음, extra 없음, predicted 안전\n")
			TEXT("  '~하지 마', '~하지 마라', '~하지 말 것', '~하면 안 된다'처럼 하지 말라는 문장은 하지 말라는 그 일을 한 쪽을 고르고 predicted는 피해다. 하지 않은 쪽을 고르지 않는다. 고를 것이 '비를 맞음', '비를 피함'이라면:\n  '비 맞지 마', '비는 맞지 말 것', '비를 맞으면 안 된다' -> extra '비를 맞음', predicted 피해\n")
			TEXT("- predicted: 문장이 나쁜 일을 적었으면 다쳤다는 말이 없어도 피해다. 몸이나 화물이 붙거나 묶이는 것, 화물이 없어지거나 못 쓰게 되는 것, 나가지 못하고 같은 곳을 헤매는 것이 모두 피해다. '꽃이 시든다', '잡힌다', '다친다', '손이 차가워졌다', '~하면 안 된다'도 피해다. 아무 일도 없거나 가려던 곳으로 제대로 나가면 안전이다.\n")
			TEXT("%s"),
			*Names, Keywords);
	}

	void DoubtUnsaidSafe(const FString& Sentence, FUnchangedHypothesis& Slots)
	{
		if (Slots.Predicted != EUnchangedOutcome::Delivered)
		{
			return;
		}
		// the same words as Tools/llm_eval/run_eval_v5.py (SAFE_WORDS): change both together. "야 ", "야만", "야한" and the like are the
		// endings of "~해야 한다": what must be done is what is safe
		for (const TCHAR* Word : { TEXT("괜찮"), TEXT("무사"), TEXT("아무 일"), TEXT("안전"), TEXT("된다"), TEXT("멀쩡"), TEXT("문제없"), TEXT("문제가 없"), TEXT("문제 없"), TEXT("탈 없"), TEXT("탈이 없"), TEXT("별일"), TEXT("별 일"), TEXT("다치지 않"), TEXT("배송됐"), TEXT("배송된"), TEXT("좋다"), TEXT("상관없"), TEXT("이상 없"), TEXT("아무렇지"), TEXT("끄떡없"), TEXT("충분"), TEXT("야 "), TEXT("야만"), TEXT("야한"), TEXT("야된"), TEXT("야함") })
		{
			if (Sentence.Contains(Word))
			{
				return;
			}
		}
		Slots.Predicted = EUnchangedOutcome::Unknown;
	}

	// The words below are the same as in Tools/llm_eval/run_eval_v5.py (knocked_however_often, forbidden_means_harm):
	// change both together
	void KnockedHoweverOften(const FString& Sentence, FUnchangedHypothesis& Slots)
	{
		const auto Has = [&Sentence](std::initializer_list<const TCHAR*> Words)
		{
			for (const TCHAR* Word : Words)
			{
				if (Sentence.Contains(Word))
				{
					return true;
				}
			}
			return false;
		};
		// knocking forbidden is a sentence about knocking, whatever count the model gave it
		if (Has({ TEXT("두드리지 마"), TEXT("두드리지 말"), TEXT("노크하지 마"), TEXT("노크하지 말"), TEXT("노크 금지") }))
		{
			Slots.KnockCount = UnchangedReview::KnockedAny;
			return;
		}
		const bool bKnocking = Has({ TEXT("두드리"), TEXT("두드려"), TEXT("두드린"), TEXT("노크") })
			&& !Has({ TEXT("두드리지 않"), TEXT("노크하지 않"), TEXT("노크 없이"), TEXT("노크를 하지 않"), TEXT("안 두드"), TEXT("노크 안 "), TEXT("노크를 안 ") });
		// no count in the sentence: a count the model made up is not kept either
		const bool bCounted = Has({ TEXT("번"), TEXT("회"), TEXT("차례") });
		if (bKnocking && Slots.Reply == EUnchangedReplySlot::Unspecified && (Slots.KnockCount < 0 || (Slots.KnockCount >= 1 && !bCounted)))
		{
			Slots.KnockCount = UnchangedReview::KnockedAny;
		}
		else if (Slots.KnockCount < 0)
		{
			Slots.KnockCount = -1;
		}
	}

	void ForbiddenMeansHarm(const FString& Sentence, FUnchangedHypothesis& Slots)
	{
		if (Slots.Predicted != EUnchangedOutcome::Unknown)
		{
			return;
		}
		FString Said = Sentence.TrimStartAndEnd();
		while (Said.EndsWith(TEXT(".")) || Said.EndsWith(TEXT("!")) || Said.EndsWith(TEXT(" ")))
		{
			Said.LeftChopInline(1);
		}
		for (const TCHAR* Ending : { TEXT("지 마"), TEXT("지마"), TEXT("지 마라"), TEXT("지마라"), TEXT("지 말 것"), TEXT("지 말라"), TEXT("지 마시오"), TEXT("지 마십시오"),
			TEXT("면 안 된다"), TEXT("면 안된다"), TEXT("면 안 돼"), TEXT("면 안돼"), TEXT("금지") })
		{
			if (Said.EndsWith(Ending))
			{
				Slots.Predicted = EUnchangedOutcome::Harmed;
				return;
			}
		}
	}

	void WaitedUntilMeansAfter(const FString& Sentence, FUnchangedHypothesis& Slots)
	{
		// the same test as wait_until_means_after in Tools/llm_eval/run_eval_v5.py: change both together
		if (Slots.Predicted != EUnchangedOutcome::Delivered || !Sentence.Contains(TEXT("때까지")))
		{
			return;
		}
		for (TPair<FName, bool>& Flag : Slots.Flags)
		{
			Flag.Value = false;
		}
	}

	void FillSlots(const FString& Sentence, int32 FloorNumber, FOnSlotsFilled OnDone)
	{
		SchemaFloor = FloorNumber;
		const FString User = FString::Printf(TEXT("검토 대상 층: %d층\n가설: %s\n\nJSON으로만 답하라."), FloorNumber, *Sentence);
		const TArray<TSharedPtr<FJsonValue>> Messages = {
			MakeShared<FJsonValueObject>(MakeMessage(TEXT("system"), FString(ParseSystemPrompt) + MakeExtraPrompt(FloorNumber))),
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

			DoubtUnsaidSafe(Sentence + TEXT(" "), Slots);
			KnockedHoweverOften(Sentence, Slots);
			ForbiddenMeansHarm(Sentence, Slots);

			const auto Finish = [OnDone, Sentence, StartTime](FUnchangedHypothesis& Read)
			{
				WaitedUntilMeansAfter(Sentence, Read);
				UE_LOG(LogProjectUnchanged, Log, TEXT("LLM slots for \"%s\" in %.1fs: %s"), *Sentence, FPlatformTime::Seconds() - StartTime,
					*UnchangedReview::DescribeHypothesis(Read).ToString());
				OnDone(true, Read, FString());
			};
			// one of the later floors' conditions was picked: which side of it is asked twice more
			if (Slots.Flags.Num() == 1 && CVarSideVotes.GetValueOnGameThread())
			{
				for (const UnchangedReview::FCondition& Condition : UnchangedReview::GetConditions())
				{
					if (Slots.Flags.Contains(FName(Condition.Key)))
					{
						AskSides(Sentence, Condition, Slots, Finish);
						return;
					}
				}
			}
			Finish(Slots);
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

	FString GetModel()
	{
		return CVarModel.GetValueOnGameThread();
	}

	void SetModel(const FString& Name)
	{
		const FString Before = GetModel();
		if (Name.IsEmpty() || Name == Before)
		{
			return;
		}

		// two models held at once is more graphics memory than the game leaves: an empty chat with keep_alive 0 unloads one
		TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
		Body->SetStringField(TEXT("model"), Before);
		Body->SetArrayField(TEXT("messages"), TArray<TSharedPtr<FJsonValue>>());
		Body->SetNumberField(TEXT("keep_alive"), 0);
		FString Out;
		const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Out);
		FJsonSerializer::Serialize(Body, Writer);
		MakeRequest(Out)->ProcessRequest();

		CVarModel->Set(*Name, ECVF_SetByConsole);
	}

	void ListInstalledModels(FOnModelsListed OnDone)
	{
		// the list lives beside the chat endpoint: .../api/chat -> .../api/tags
		FString Url = CVarUrl.GetValueOnGameThread();
		const int32 Api = Url.Find(TEXT("/api/"), ESearchCase::IgnoreCase, ESearchDir::FromEnd);
		Url = (Api != INDEX_NONE ? Url.Left(Api) : Url) + TEXT("/api/tags");

		TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
		Request->SetURL(Url);
		Request->SetVerb(TEXT("GET"));
		// a server that is there answers this at once; one that is not should not keep the settings screen waiting
		Request->SetTimeout(4.0f);
		Request->OnProcessRequestComplete().BindLambda([OnDone](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected)
		{
			TArray<FString> Names;
			TSharedPtr<FJsonObject> Root;
			const TArray<TSharedPtr<FJsonValue>>* Models = nullptr;
			if (!bConnected || !Response.IsValid() || !EHttpResponseCodes::IsOk(Response->GetResponseCode())
				|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Response->GetContentAsString()), Root) || !Root.IsValid()
				|| !Root->TryGetArrayField(TEXT("models"), Models))
			{
				OnDone(false, Names);
				return;
			}
			for (const TSharedPtr<FJsonValue>& Model : *Models)
			{
				const TSharedPtr<FJsonObject>* Object = nullptr;
				FString Name;
				if (Model.IsValid() && Model->TryGetObject(Object) && (*Object)->TryGetStringField(TEXT("name"), Name))
				{
					Names.Add(Name);
				}
			}
			OnDone(true, Names);
		});
		Request->ProcessRequest();
	}
}
