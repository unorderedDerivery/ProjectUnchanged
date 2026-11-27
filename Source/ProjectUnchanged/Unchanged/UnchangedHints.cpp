// ProjectUnchanged - the hint window's sentences, as written in Docs/기획/확정_정리.md: forty stuck places, three steps each.
// Nothing here is made up while the game runs; when a record or a rule changes, the sentence about it is changed there and here.

#include "UnchangedHints.h"
#include "UnchangedRuleIds.h"

namespace UnchangedHints
{
	FString ShownName(const FUnchangedHint& Hint)
	{
		FString Name = Hint.Name;
		int32 At = INDEX_NONE;
		if (Name.EndsWith(TEXT("일차)")) && Name.FindLastChar(TEXT('('), At))
		{
			Name = Name.Left(At).TrimEnd();
		}
		return Name;
	}

	static TArray<FUnchangedHint> Make()
	{
		TArray<FUnchangedHint> Hints;
		const auto Add = [&Hints](const TCHAR* Id, int32 Floor, const TCHAR* Name, const TCHAR* Where, const TCHAR* What, const TCHAR* Answer,
			TArray<FName> RuleIds, TArray<FName> EvidenceIds, int32 FromDay = 0)
		{
			FUnchangedHint& Hint = Hints.AddDefaulted_GetRef();
			Hint.Id = Id;
			Hint.FloorNumber = Floor;
			Hint.Name = Name;
			Hint.Steps[0] = Where;
			Hint.Steps[1] = What;
			Hint.Steps[2] = Answer;
			Hint.RuleIds = MoveTemp(RuleIds);
			Hint.EvidenceIds = MoveTemp(EvidenceIds);
			Hint.FromDay = FromDay;
		};


		// getting about: the elevator and the stairs. Kept with floor 1, where their notices hang, and listed on every floor
		Add(TEXT("HM_CHIME"), 1, TEXT("엘리베이터 도착음"),
			TEXT("엘리베이터 칸 안 뒷벽의 안내문, 회사 업무 안내."),
			TEXT("문이 열릴 때 도착음이 몇 번 울렸는지 센다."),
			TEXT("두 번 울리면 내리지 않는다. 칸 안에서 같은 층을 다시 누르면 문이 닫혔다 열리며 한 번 울린다. 그때 내린다."),
			{ UnchangedRuleId::DoubleChime }, {});
		Add(TEXT("HM_CLIMB"), 1, TEXT("계단에서 꽃이 시든다 (오르다가)"),
			TEXT("1층 계단 입구 게시문 1번."),
			TEXT("한 계단실에서 몇 층을 올라왔는지 센다. 계단실 안쪽 문 위에 층수 표시가 있다."),
			TEXT("한 계단으로는 두 층까지만 오른다. 가운데 층에서 복도를 건너 반대편 계단으로 갈아탄다."),
			{ UnchangedRuleId::ThreeFloors }, {});
		Add(TEXT("HM_FOLLOWER"), 1, TEXT("계단에서 꽃이 시든다 (발소리)"),
			TEXT("1층 계단 입구 게시문 2번, 4층 바닥의 찢긴 보고 두 장."),
			TEXT("뒤에서 따라오는 발소리가 들릴 때 무엇을 했는지 떠올린다."),
			TEXT("계단 위에서는 온 쪽을 돌아보지 않는다. 걸으면서 천천히 돌아도 같다. 계단참에 서서 도는 것은 괜찮다. 첫 단과 마지막 단은 계단참으로 친다."),
			{ UnchangedRuleId::NoLookBack }, {});

		// floor 2
		Add(TEXT("H2_KNOCK"), 2, TEXT("문 앞에 두면 다친다"),
			TEXT("엘리베이터 앞 게시판."),
			TEXT("게시판 1번."),
			TEXT("두기 전에 문을 두 번 두드린다."),
			{ UnchangedRuleId::KnockTwice }, {});
		Add(TEXT("H2_LIT"), 2, TEXT("두드렸는데도 다친다 (불빛)"),
			TEXT("게시판 3번, 202호 옆 01조 보고."),
			TEXT("문 아래 틈."),
			TEXT("문 아래로 불빛이 새는 동안에는 두지 않는다. 꺼지면 둔다."),
			{ UnchangedRuleId::NotWhileLit }, {});
		Add(TEXT("H2_THIRD"), 2, TEXT("두드렸는데도 다친다 (횟수)"),
			TEXT("게시판 1번, 204호 옆 02조 보고."),
			TEXT("몇 번 두드렸는지 센다."),
			TEXT("두 번만 두드린다. 대답을 들은 뒤에는 다시 두드리지 않는다."),
			{ UnchangedRuleId::NoThirdKnock }, {});
		Add(TEXT("H2_PROBE"), 2, TEXT("208호"),
			TEXT("208호 옆 04조 보고."),
			TEXT("이쪽이 두드리기 전에 안에서 나는 소리."),
			TEXT("안에서 먼저 두드리면 대답하지 않는다. 멎을 때까지 문에 손대지 않는다."),
			{ UnchangedRuleId::DontAnswerProbe }, {});
		Add(TEXT("H2_REPLY"), 2, TEXT("204호"),
			TEXT("204호 옆 02조 보고."),
			TEXT("두 번 두드린 뒤 안에서 돌려주는 소리."),
			TEXT("안에서 대답하는 동안에는 내려놓지 않는다. 그친 뒤에 둔다."),
			{ UnchangedRuleId::WaitForReply }, {});

		// floor 3
		Add(TEXT("H3_BOARD"), 3, TEXT("게시판이 어제와 다르다 (4일차)"),
			TEXT("어제 찍은 게시판 사진."),
			TEXT("태블릿 증거 화면에서 두 장이 나란히 나온다. 1번과 3번을 견준다."),
			TEXT("오늘 것은 긁혀서 글자가 빠졌다. 어제 사진대로 한다. 두드리지 않고, 불이 꺼지면 움직이지 않는다."),
			{ UnchangedRuleId::NoKnock }, { FName(TEXT("EV-3-02")) }, 4);
		Add(TEXT("H3_DARK"), 3, TEXT("복도 불이 나간다 (걷다가, 사진을 찍다가)"),
			TEXT("엘리베이터 쪽 복도의 05조 보고, 게시판과 안내도 사이의 05조 보고."),
			TEXT("불이 나가기 직전에 깜빡인다. 붙여 두겠다던 사진이 보고 아래에 있는지 본다."),
			TEXT("꺼져 있는 동안 그 자리에 가만히 선다. 걷지 않고 사진도 찍지 않는다. 켜지면 다시 움직인다."),
			{ UnchangedRuleId::StillInDark }, { FName(TEXT("EV-3-N5")) });
		Add(TEXT("H3_LIT"), 3, TEXT("303호, 306호"),
			TEXT("바닥과 문 앞의 찢긴 종이."),
			TEXT("03조의 위쪽 조각(19:10)과 303호 앞의 아래쪽 조각을 잇는다."),
			TEXT("문 아래 불빛이 켜져 있는 동안에는 두지 않는다. 꺼진 직후에 두고 물러난다."),
			{ UnchangedRuleId::NoCargoWhileLit }, { FName(TEXT("EV-3-T1")), FName(TEXT("EV-3-T4")) });
		Add(TEXT("H3_MAT"), 3, TEXT("매트가 있는 집 (301호, 304호, 309호)"),
			TEXT("서쪽 복도, 301호로 가는 길의 03조 보고."),
			TEXT("문 앞 매트의 색."),
			TEXT("젖은 매트를 밟지 않는다. 매트 옆에 서서 둔다."),
			{ UnchangedRuleId::WetMat }, {});
		Add(TEXT("H3_PAGES"), 3, TEXT("302호, 304호"),
			TEXT("가운데 복도 바닥과 게시판 앞 바닥의 찢긴 종이 두 장 (05조, 아래쪽 조각은 4일차)."),
			TEXT("문 안쪽에서 나는 종이 넘기는 소리."),
			TEXT("소리가 나는 동안에는 두지 않는다. 그친 뒤에 둔다."),
			{ UnchangedRuleId::NotWhileReading }, { FName(TEXT("EV-3-N3")), FName(TEXT("EV-3-T6")) });
		Add(TEXT("H3_GRASS"), 3, TEXT("발소리가 이상하다"),
			TEXT("306호 문 앞과 비상구 앞 바닥의 찢긴 종이 두 장 (03조, 아래쪽 조각은 4일차)."),
			TEXT("걸을 때 발밑에서 나는 소리. 그 소리가 나는 채로 화물을 두었는지."),
			TEXT("풀 밟는 소리가 나는 동안에는 두지 않는다. 비상계단 문 안에 들어갔다 나오면 그친다."),
			{ UnchangedRuleId::NotOnGrass }, { FName(TEXT("EV-3-T5")), FName(TEXT("EV-3-T2")) });

		// floor 4
		Add(TEXT("H4_OFFPLAN"), 4, TEXT("가운데 복도의 문"),
			TEXT("게시판의 번호, 게시판 옆 06조 보고."),
			TEXT("안내도 사진에서 가운데 복도의 문을 센다."),
			TEXT("안내도에 없는 문은 조사도, 노크도, 화물도 하지 않는다. 지나가는 것은 괜찮다."),
			{ UnchangedRuleId::NotOnMap }, {});
		Add(TEXT("H4_TWO404"), 4, TEXT("404호가 둘이다 (6일차)"),
			TEXT("안내도 사진, 가운데 복도의 08조 보고."),
			TEXT("두 문 가운데 안내도에 그려진 쪽."),
			TEXT("안내도에 있는 404호에 둔다."),
			{ UnchangedRuleId::NotOnMap }, {}, 6);
		Add(TEXT("H4_LAMPS"), 4, TEXT("복도가 어두워진다"),
			TEXT("게시판 3번."),
			TEXT("남은 등이 몇 개인지 센다."),
			TEXT("마지막 등이 꺼지기 전에 계단실 문을 지나갔다 온다. 등이 다시 켜진다."),
			{ UnchangedRuleId::LeaveBeforeDark }, {});
		Add(TEXT("H4_SHOES"), 4, TEXT("신발이 있는 집"),
			TEXT("403호 옆 06조 보고."),
			TEXT("신발 코가 어느 쪽을 향하는지. 보고 있는 동안에는 돌지 않는다."),
			TEXT("신발 코가 복도 쪽이면 두지 않는다. 눈을 뗐다가 문 쪽으로 돌아간 것을 보면서 둔다."),
			{ UnchangedRuleId::ShoesOut }, {});
		Add(TEXT("H4_ONESHOE"), 4, TEXT("신발이 한 짝뿐인 집"),
			TEXT("가운데 복도 남쪽 벽의 08조 보고."),
			TEXT("가운데 복도 바닥."),
			TEXT("떨어져 있는 한 짝을 주워 그 집 문 앞에 맞춰 놓은 뒤에 둔다."),
			{ UnchangedRuleId::OneShoe }, {});
		Add(TEXT("H4_BLINK"), 4, TEXT("상자가 손에서 안 떨어진다"),
			TEXT("가운데 복도 바닥과 서쪽 복도 끝의 찢긴 종이 두 장."),
			TEXT("등이 하나 꺼진 직후 남은 등이 어떻게 되는지."),
			TEXT("등이 깜빡이는 동안에는 내려놓지 않는다. 멎은 뒤에 둔다."),
			{ UnchangedRuleId::NotWhileBlinking }, { FName(TEXT("EV-4-T4")), FName(TEXT("EV-4-T5")) });
		Add(TEXT("H4_NOLABEL"), 4, TEXT("갈 집이 없는 화물 (6일차)"),
			TEXT("카운터의 상자들, 서쪽 복도의 10조 보고."),
			TEXT("송장 딱지에 호수가 적히지 않은 상자."),
			TEXT("어느 문에도 두지 않는다. 1층 카운터에 되돌려 놓는다."),
			{ UnchangedRuleId::ErasedLabel }, {}, 6);
		Add(TEXT("H4_406"), 4, TEXT("406호를 못 찾겠다"),
			TEXT("동쪽 복도의 07조 보고."),
			TEXT("안내도에서 계단실부터 문을 센다."),
			TEXT("문패의 숫자가 지워진 문이 406호다. 그 문에 둔다."),
			{}, { FName(TEXT("EV-4-N6")) });
		Add(TEXT("H4_SILENT"), 4, TEXT("걷다가 꽃이 시든다"),
			TEXT("가운데 복도 북쪽 벽의 06조 보고."),
			TEXT("걸을 때 내 발소리가 나는지."),
			TEXT("내 발소리가 나지 않으면 더 가지 않는다. 세 걸음 물러나 소리가 돌아올 때까지 기다린다."),
			{ UnchangedRuleId::SilentSteps }, { FName(TEXT("EV-4-N7")) });

		// floor 5
		Add(TEXT("H5_RIPPLE"), 5, TEXT("문 아래에서 물결이 나온다"),
			TEXT("게시판 2번, 502호 옆 09조 보고."),
			TEXT("문 아래의 고리 모양 물결과 찰랑이는 소리."),
			TEXT("물결이 번져 나오는 동안에는 두지 않는다. 멎으면 둔다."),
			{ UnchangedRuleId::NotWhileRippling }, {});
		Add(TEXT("H5_BOARD"), 5, TEXT("게시판 셋째 줄이 이상하다"),
			TEXT("게시판 아래의 물."),
			TEXT("물을 겨누고 2초 동안 가만히 서 있으면 물에 비친 게시판을 읽을 수 있다. 셋째 줄과 끝줄을 벽의 것과 견준다."),
			TEXT("벽의 셋째 줄은 계단참 안내문을 베낀 것이다. 진짜 3번은 물에 비친다. 받침이 물에 잠겨 있으면 두지 않는다."),
			{ UnchangedRuleId::DrySill }, { FName(TEXT("EV-5-02")) });
		Add(TEXT("H5_BOX"), 5, TEXT("떠 있는 상자"),
			TEXT("게시판 옆 09조 보고, 가운데 복도 10조 보고의 비고 1."),
			TEXT("09조 보고의 줄마다 첫 글자."),
			TEXT("뜬상자건지지마. 물에 떠 있는 것은 상자든 종이든 건지지 않는다."),
			{ UnchangedRuleId::NoFloatingBox }, { FName(TEXT("EV-5-N1")) });
		Add(TEXT("H5_TAKEN"), 5, TEXT("받침에 상자가 이미 있다"),
			TEXT("동쪽 복도의 11조 작업 일지."),
			TEXT("돌아오지 않은 줄이 505호로 떠났을 때 받침에 무엇이 있었는지. 줄마다 적힌 시각."),
			TEXT("먼저 놓인 상자가 있는 받침에는 두지 않는다. 그 상자가 없어진 뒤에 둔다."),
			{ UnchangedRuleId::SillTaken }, { FName(TEXT("EV-5-N5")) });
		Add(TEXT("H5_COPIES"), 5, TEXT("같은 서식의 낯선 종이"),
			TEXT("벽에 붙은 보고의 머리줄과 '위치' 줄."),
			TEXT("'위치' 줄이 이 층인지. 이 층에 온 조가 붙인 종이인지."),
			TEXT("다른 층의 일이 적힌 종이는 이 층의 수칙이 아니다. 동쪽 복도 11조 메모가 그런 종이를 짚어 준다."),
			{}, { FName(TEXT("EV-5-C1")), FName(TEXT("EV-5-C2")), FName(TEXT("EV-5-C3")), FName(TEXT("EV-5-C4")) });
		Add(TEXT("H5_PAPER"), 5, TEXT("떠 있는 종이"),
			TEXT("게시판 옆 벽의 09조 보고."),
			TEXT("사례 1. 뒤에 무엇이 적혀 있는지."),
			TEXT("물에 떠 있는 것은 종이든 상자든 건지지 않는다."),
			{ UnchangedRuleId::NoFloatingPaper }, { FName(TEXT("EV-5-N6")) });
		Add(TEXT("H5_PLATE"), 5, TEXT("문패가 이상하다 (8일차)"),
			TEXT("가운데 복도 북쪽 벽의 회사 배송 기록. 다섯 줄이 저마다 다른 조인 쪽이다. 같은 줄만 다섯 번 적힌 옆 종이가 아니다."),
			TEXT("미복귀 두 건에서 벽의 문패와 물에 비친 문패가 어떻게 달랐는지. 문패 아래 물에 비친 숫자는 뒤집혀 보인다."),
			TEXT("505호와 507호가 자리를 바꿨다. 벽의 문패와 안내도는 그대로라 틀리다. 문패 아래 물에 비친 숫자가 송장과 같은 문에 둔다."),
			{ UnchangedRuleId::MirrorPlate }, { FName(TEXT("EV-5-N7")) }, 8);
		Add(TEXT("H5_SILL"), 5, TEXT("받침이 둘이다 (8일차)"),
			TEXT("동쪽 복도, 506호로 가는 길의 사진 두 장."),
			TEXT("동그라미가 있는 사진의 받침 윗면."),
			TEXT("노란 선이 있는 받침에 둔다. 선이 없는 높은 받침은 베낀 것이다."),
			{ UnchangedRuleId::MarkedSill }, { FName(TEXT("EV-5-N8")) }, 8);
		Add(TEXT("H5_MIRRORED"), 5, TEXT("받침에 올렸는데 다친다 (물에 비친 상자)"),
			TEXT("게시판 아래 물에 비친 게시판 4번, 안내도 동쪽 벽의 09조 보고(두 번 붙어 적힌 낱말)."),
			TEXT("그 받침이 물에 어떻게 비치는지."),
			TEXT("물에 비친 받침에 상자가 있으면 그 문에 두지 않는다. 그 화물은 1층 카운터에 되돌린다."),
			{ UnchangedRuleId::MirroredBox }, { FName(TEXT("EV-5-N11")) });
		Add(TEXT("H5_SURGE"), 5, TEXT("물에 쓸려 다친다"),
			TEXT("가운데 복도의 10조 보고."),
			TEXT("발밑의 물이 가운데 복도 한가운데로 모여들고 수면이 낮아지는 때. 보고의 사례 2와 사례 3에서 대원이 선 자리의 호수."),
			TEXT("물이 가운데로 모여들면 물이 지나가는 길에 서 있지 않는다. 날개 끝에서 안으로 꺾인 짧은 복도(502·504·507·508호 문 앞)로 들어가 지나갈 때까지 기다린다. 날개의 맨 끝 벽 앞(501·505·506·509호 문 앞)을 포함해 다른 곳은 어디에 서 있어도 물이 닿는다. 화물과는 상관없다."),
			{ UnchangedRuleId::NotDuringSurge }, {});

		// floor 6
		Add(TEXT("H6_BOARDS"), 6, TEXT("게시판이 둘이다"),
			TEXT("두 게시판 사이의 12조 작업 일지."),
			TEXT("일지의 시각이 뒤섞여 있다. 시각 순으로 다시 놓고 내용의 첫 글자를 읽는다."),
			TEXT("비친쪽이진짜. 발밑의 물에 비치는 왼쪽 게시판이 진짜다."),
			{}, { FName(TEXT("EV-6-N1")), FName(TEXT("EV-6-02")) });
		Add(TEXT("H6_SHELF"), 6, TEXT("화물을 어디에 두나"),
			TEXT("왼쪽 게시판 1번과 2번."),
			TEXT("오른쪽 게시판은 낱말 자리가 뒤섞여 있다."),
			TEXT("문 옆 선반에 올린다. 물에 내려놓지 않는다."),
			{ UnchangedRuleId::NoWetCargo }, {});
		Add(TEXT("H6_RISE"), 6, TEXT("물이 차오른다"),
			TEXT("왼쪽 게시판 3번."),
			TEXT("벽의 빨간 줄과 수면."),
			TEXT("물이 빨간 줄을 넘으면 계단실에 다녀온다. 돌아오면 낮아져 있다."),
			{ UnchangedRuleId::LeaveAtLine }, {});
		Add(TEXT("H6_TWINS"), 6, TEXT("같은 보고가 두 장이다"),
			TEXT("두 장이 붙은 벽 아래의 물, 두 장을 다 읽고 닫을 때 나오는 말."),
			TEXT("어느 장이 발밑의 물에 비치는지."),
			TEXT("물에 비치는 장이 진짜다. 비치지 않는 장은 결과가 뒤집혀 있다. 짝 없이 붙은 종이도 같은 기준으로 가린다."),
			{}, { FName(TEXT("EV-6-N2B")), FName(TEXT("EV-6-N3B")), FName(TEXT("EV-6-N4B")), FName(TEXT("EV-6-N5B")), FName(TEXT("EV-6-N6B")), FName(TEXT("EV-6-C1")), FName(TEXT("EV-6-C2")) });
		Add(TEXT("H6_TWOSHELVES"), 6, TEXT("선반이 둘인 집"),
			TEXT("그 집 옆의 12조 일지 두 장."),
			TEXT("두 선반의 높이."),
			TEXT("가슴 높이 선반에 올린다. 물에 닿을 만큼 낮은 선반은 베낀 것이다."),
			{ UnchangedRuleId::RealShelf }, {});
		Add(TEXT("H6_TWO605"), 6, TEXT("605호가 둘이다"),
			TEXT("가운데 복도의 12조 일지 두 장."),
			TEXT("문패가 붙은 자리."),
			TEXT("문패가 문 위 가운데에 붙은 쪽에 둔다. 문 옆 벽에 붙은 쪽은 조사도 하지 않는다."),
			{ UnchangedRuleId::NotOnMap }, {});
		Add(TEXT("H6_FLOWER"), 6, TEXT("선반에 꽃이 놓여 있다 (10일차)"),
			TEXT("계단 앞의 12조 일지 두 장."),
			TEXT("선반 위에 놓인 것이 내가 지닌 무엇과 같은지."),
			TEXT("선반 위의 꽃은 집지 않는다. 화물은 꽃 옆에 올린다."),
			{ UnchangedRuleId::ShelfFlower }, {}, 10);
		Add(TEXT("H6_REFLECTION"), 6, TEXT("내 모습이 딴 데 서 있다"),
			TEXT("동쪽 복도의 12조 일지 두 장."),
			TEXT("발밑의 물에 비친 모습이 어디 있는지."),
			TEXT("발밑으로 돌아온 뒤에 선반에 올린다."),
			{ UnchangedRuleId::ReflectionHome }, {});
		Add(TEXT("H6_NOLABEL"), 6, TEXT("갈 집이 없는 화물 (10일차)"),
			TEXT("카운터의 상자들, 엘리베이터 앞의 10조 보고 두 장."),
			TEXT("송장의 보내는 이 칸에 무엇이 적혀 있는지."),
			TEXT("선반에 올리지 않는다. 1층 카운터에 되돌려 놓는다."),
			{ UnchangedRuleId::ErasedLabel }, {}, 10);

		// floors 7 and 8: what the boards say is listed with them; the rest is on the alley walls
		Add(TEXT("H7_BOARDS"), 7, TEXT("게시판이 둘이다"),
			TEXT("계단 문 안쪽의 공통 게시문과 그 층 게시판."),
			TEXT("7층 게시판 4번이 1번과 맞는지. 게시판 옆 13조 보고(07-1)."),
			TEXT("7층 게시판 4번은 끝줄 위에 더해진 거짓이다. 화물을 든 채로도 발소리에는 돌아본다."),
			{}, { FName(TEXT("EV-7-01")), FName(TEXT("EV-7-N1")) });
		Add(TEXT("H7_LOOKBACK"), 7, TEXT("화물을 내려놓을 때 다친다"),
			TEXT("7층 게시판 1번, 게시판 옆 13조 보고(07-1)."),
			TEXT("내려놓기 직전에 무엇을 했는지."),
			TEXT("내려놓기 전에 온 길을 한 번 돌아본다. 돌아본 뒤 몇 초 안에 내려놓는다."),
			{ UnchangedRuleId::LookBeforePlacing }, {});
		Add(TEXT("H7_PRINTSBACK"), 7, TEXT("발자국 위를 걸어 다친다"),
			TEXT("공통 게시문 5번, 게시판 옆 11조 보고(07-2)."),
			TEXT("방금 돌아봐서 생긴 발자국이 어느 길에 찍혔는지."),
			TEXT("새로 찍힌 발자국 위로는 되돌아가지 않는다. 옆 골목으로 돌아간다. 8층에서도 같다."),
			{ UnchangedRuleId::NotBackOverPrints }, {});
		Add(TEXT("H7_TWOROWS"), 7, TEXT("돌아봤는데도 다친다 (발자국 두 줄)"),
			TEXT("서쪽 긴 길의 12조 보고(07-4)."),
			TEXT("돌아봤을 때 발자국이 몇 줄이었는지."),
			TEXT("발자국이 두 줄이면 하나가 더 온다. 앞을 보고 몇 걸음 뒤 다시 들리는 발소리에 한 번 더 돌아본다."),
			{ UnchangedRuleId::TwoRows }, {});
		Add(TEXT("H7_STAIR"), 7, TEXT("안쪽 계단을 올라 다친다"),
			TEXT("7층 게시판 3번, 안쪽 계단으로 가는 길목의 12조 보고(07-5)."),
			TEXT("오른 계단의 첫 단에 무엇이 있었는지."),
			TEXT("첫 단에 발자국이 찍힌 안쪽 계단으로는 그날 오르지 않는다. 다른 계단을 쓴다."),
			{ UnchangedRuleId::PrintedStair }, {});
		Add(TEXT("H7_DOORPRINTS"), 7, TEXT("문 앞에 발자국이 있다"),
			TEXT("서쪽 집들 앞의 13조 보고(07-6)."),
			TEXT("문 앞 바닥의 발자국이 어디로 나 있는지."),
			TEXT("문 앞에 발자국이 먼저 와 있는 집에는 두지 않는다. 멀리 다녀오면 자국이 없다."),
			{ UnchangedRuleId::PrintsAtDoor }, {});
		Add(TEXT("H7_DARK"), 7, TEXT("어두운 칸에서 돌아봤는데 다친다"),
			TEXT("계단 문 안쪽 벽, 공통 게시문 옆의 11조 보고(07-7). 골목 벽의 분필 글자."),
			TEXT("돌아본 자리의 등이 켜져 있었는지."),
			TEXT("등이 꺼진 칸에서는 돌아보지 않는다. 발소리에는 돌아봐야 하니, 불이 켜진 칸까지 가서 돌아본다."),
			{ UnchangedRuleId::DarkCell }, {});
		Add(TEXT("H7_GREEN"), 7, TEXT("초록 불 밑을 지나 다친다"),
			TEXT("공통 게시문 3번, 8층 게시판 옆 13조 보고(08-2)."),
			TEXT("초록 불을 어떻게 했을 때 꺼졌는지."),
			TEXT("초록 불은 끄고 지나간다. 등을 화면 가운데 두고 잠시 바라보면 꺼진다. 8층에서 빈손이면 꺼지지 않으니 돌아간다(공통 게시문 3번)."),
			{}, { FName(TEXT("EV-8-N2")) });
		Add(TEXT("H8_LOOKDOWN"), 8, TEXT("다리 위에서 다친다 (시선)"),
			TEXT("8층 게시판 1번."),
			TEXT("다리 위에서 어디를 보고 있었는지."),
			TEXT("다리 위에서는 아래를 내려다보지 않는다. 앞을 보고 건넌다."),
			{ UnchangedRuleId::NoLookDown }, {});
		Add(TEXT("H8_BRIDGE"), 8, TEXT("다리 위에서 다친다"),
			TEXT("8층 게시판 2번, 태블릿의 통행 기록에서 13조 대원 3의 마지막 줄."),
			TEXT("다리를 건널 때 손에 무엇이 있었는지."),
			TEXT("다리는 화물을 든 채로만 건넌다. 마지막 화물을 어디에 둘지 미리 정한다."),
			{ UnchangedRuleId::BridgeCarrying }, {});
		Add(TEXT("H8_SENDER"), 8, TEXT("화물을 두는데 다친다 (보내는 이)"),
			TEXT("8층 게시판 3번, 서쪽 골목의 13조 보고(08-3)."),
			TEXT("바로 앞에 둔 화물과 이 화물의 보내는 이."),
			TEXT("보내는 이가 같은 화물은 이어서 두지 않는다. 사이에 다른 화물을 하나 둔다. 7층 화물이어도 된다."),
			{ UnchangedRuleId::SenderApart }, {});
		Add(TEXT("H8_BELL"), 8, TEXT("벨이 울린 집"),
			TEXT("12일차부터 8층 게시판 4번, 초록 등 아래 11조의 글."),
			TEXT("넷째 줄이 참인지. 초록 불빛 아래에서 그 글에 무엇이 남는지."),
			TEXT("누르지 않았는데 벨이 울린 집에는 다른 화물을 든 채로 두지 않는다. 8층 게시판의 넷째 줄은 참이다."),
			{ UnchangedRuleId::BellLast }, {}, 12);
		Add(TEXT("H8_DOWN"), 8, TEXT("계단을 내려가 다친다"),
			TEXT("8층 게시판 옆의 11조 보고(08-5)."),
			TEXT("어느 계단으로 올라왔는지."),
			TEXT("올라온 안쪽 계단으로는 내려가지 않는다. 다른 계단으로 내려간다."),
			{ UnchangedRuleId::NotDownTheWayUp }, {});
		Add(TEXT("H8_RUN"), 8, TEXT("골목에서 다친다 (걸음)"),
			TEXT("8층 게시판 옆, 12조의 사고 기록(08-11)."),
			TEXT("다친 줄들에 같은 것이 무엇인지. 자리도 화물 수도 시각도 제각각이다."),
			TEXT("8층 골목에서는 뛰지 않는다. 걸어서 다닌다."),
			{ UnchangedRuleId::NoRunning }, {});
		Add(TEXT("H8_BLINK"), 8, TEXT("깜빡이는 초록 불"),
			TEXT("8층 게시판 옆의 13조 보고(08-6)."),
			TEXT("바라봤을 때 불이 어두워졌는지 환해졌는지."),
			TEXT("깜빡이는 초록 불은 바라보지 않는다. 돌아서 다른 길로 간다."),
			{ UnchangedRuleId::BlinkingGreen }, {}, 12);

		// floor 9: manners. Most are said on the offline tablet before they could go wrong
		Add(TEXT("H9_KNOCK"), 9, TEXT("문을 두드렸는데 다친다"),
			TEXT("9층 게시판 2번."),
			TEXT("늦은 시간이다."),
			TEXT("9층에서는 문을 두드리지 않는다."),
			{ UnchangedRuleId::NoKnock }, {});
		Add(TEXT("H9_PHOTO"), 9, TEXT("배송 사진"),
			TEXT("9층 게시판 3번, 남서쪽 날개의 13조 보고(09-1), 태블릿의 업무 안내."),
			TEXT("사진에 무엇이 함께 나와야 하는지, 몇 장을 찍었는지."),
			TEXT("배송 사진은 상자를 둔 뒤, 상자와 호수가 함께 나오게, 한 번만 찍는다. 떠나기 전에."),
			{ UnchangedRuleId::PhotoAfterPlacing, UnchangedRuleId::PlateInPhoto, UnchangedRuleId::OneShutter }, {});
		Add(TEXT("H9_OTHERS"), 9, TEXT("문을 찍었는데 다친다"),
			TEXT("태블릿의 업무 안내."),
			TEXT("찍은 문에 그날 배송이 있었는지."),
			TEXT("배송이 없는 집의 문은 찍지 않는다."),
			{ UnchangedRuleId::NotOthersDoors }, {});
		Add(TEXT("H9_WAYBILL"), 9, TEXT("송장"),
			TEXT("9층 게시판 4·5번, 태블릿 업무 화면의 화물 목록."),
			TEXT("두기 전에 목록을 열었는지, 송장에 요청 사항이 있는지."),
			TEXT("두기 전에 태블릿의 화물 목록을 연다. '부재 시 관리실' 상자는 1층 카운터에 맡긴다."),
			{ UnchangedRuleId::ReadWaybill, UnchangedRuleId::RequestNote }, {});
		Add(TEXT("H9_STACK"), 9, TEXT("한 집에 상자가 둘"),
			TEXT("태블릿의 업무 안내, 송장의 '무거움'·'취급 주의'."),
			TEXT("어느 상자를 먼저 두었는지, 그 집 앞을 몇 번 다녀갔는지."),
			TEXT("무거운 것부터 두고 취급 주의는 맨 위에. 다녀간 집 문 앞에는 다시 가지 않는다."),
			{ UnchangedRuleId::StackOrder, UnchangedRuleId::OneVisit }, {});
		Add(TEXT("H9_PEEK"), 9, TEXT("문을 살폈는데 다친다"),
			TEXT("태블릿의 업무 안내."),
			TEXT("남의 집 문을 들여다본 것."),
			TEXT("9층에서는 문을 조사하지 않는다."),
			{ UnchangedRuleId::NoPeeking }, {});
		Add(TEXT("H9_CAMWALK"), 9, TEXT("카메라를 들고 걸었는데 다친다"),
			TEXT("태블릿의 업무 안내, 복도 벽의 12조 보고(09-2)."),
			TEXT("카메라를 든 채 얼마나 움직였는지."),
			TEXT("9층에서는 카메라를 내리고 걷는다. 찍을 자리에 서서 든다."),
			{ UnchangedRuleId::NoCameraWalking }, {});
		Add(TEXT("H9_UNLISTED"), 9, TEXT("상자가 하나 남는다"),
			TEXT("카운터의 수령 안내(받은 상자 수), 태블릿의 업무 안내, 북쪽 날개 벽의 13조 통행 확인(09-3)."),
			TEXT("받은 상자 수와 목록의 수."),
			TEXT("목록에 없는 상자도 송장에 적힌 집에 둔다. 든 채로 층을 떠나지 않는다."),
			{ UnchangedRuleId::UnlistedToo }, {}, 15);

		// floor 10: the board's own rules, then 13조's report sheets, each read its own way (their faces say the opposite),
		// then day 17's sheets about the company's order and the report that is not 13조's
		Add(TEXT("H10_CAR"), 10, TEXT("엘리베이터가 떠나 있을 때"),
			TEXT("10층 게시판 4번."),
			TEXT("두는 동안 엘리베이터 문이 열려 있었는지. 엘리베이터는 하루에 한 번 문을 닫고 잠시 떠난다."),
			TEXT("엘리베이터 문이 닫혀 있는 동안에는 두지 않는다. 문이 다시 열릴 때까지 기다린다."),
			{ UnchangedRuleId::CarDoorsOpen }, {});
		Add(TEXT("H10_DARK"), 10, TEXT("어두운 문 앞에 두면 다친다"),
			TEXT("10층 게시판 5번, 게시판 맨 위의 작업등 안내."),
			TEXT("그 문 앞이 천장 등으로 밝았는지, 작업등이 그 문을 비추고 있었는지."),
			TEXT("마감이 안 된 쪽의 어두운 문은 맞은편 작업등을 E로 돌려 그 문을 비춘 뒤에 둔다."),
			{ UnchangedRuleId::DarkDoorLit }, {});
		Add(TEXT("H10_CABLE"), 10, TEXT("작업등을 잡았는데 다친다"),
			TEXT("10층 게시판 6번."),
			TEXT("잡은 등의 전선이 이어져 있었는지, 웅웅거리는 소리가 났는지."),
			TEXT("전선이 빠져 있는데 켜져 있는 등은 손대지 않는다. 같은 문 맞은편의 다른 등을 쓴다."),
			{ UnchangedRuleId::NoCableLamp }, {});
		Add(TEXT("H10_KEEP"), 10, TEXT("작업등을 돌렸는데 다친다"),
			TEXT("10층 게시판 7번."),
			TEXT("돌린 등이 상자를 둔 문을 비추고 있었는지."),
			TEXT("상자를 둔 문을 비추는 등은 그대로 둔다. 다른 문은 그 문 맞은편의 등으로 비춘다."),
			{ UnchangedRuleId::KeepTheLight }, {});
		Add(TEXT("H10_TENTH"), 10, TEXT("작업등에서 손을 뗐는데 다친다"),
			TEXT("10층 게시판 2·8번."),
			TEXT("등이 비추던 문의 호수가 이 층에 있는 호수인지."),
			TEXT("열째 문(1010)은 비추지 않는다. 등이 그 문을 향하면 한 번 더 돌려 바닥을 향하게 하고 떠난다."),
			{ UnchangedRuleId::NotTheTenth }, {});
		Add(TEXT("H10_NOSHADOW"), 10, TEXT("내 그림자가 없는 자리"),
			TEXT("10층 게시판 9번."),
			TEXT("두려던 자리에서 문에 내 그림자가 졌는지. 화물과 벽의 그림자는 지는지."),
			TEXT("그 등의 빛에서 내 그림자만 없으면 그 등을 바닥으로 돌리고, 같은 문 맞은편의 다른 등으로 비춘 뒤에 둔다."),
			{ UnchangedRuleId::OwnShadow }, {});
		Add(TEXT("H10_BOARD"), 10, TEXT("게시판을 읽었는데 다친다"),
			TEXT("10층 게시판 10번."),
			TEXT("그날 게시판을 몇 번 열었는지."),
			TEXT("게시판은 하루에 한 번만 연다. 처음 읽을 때 사진을 찍어 두고, 다시 볼 때는 태블릿의 사진으로 본다."),
			{ UnchangedRuleId::BoardOnce }, {});
		Add(TEXT("H10_SHADOW"), 10, TEXT("그림자가 둘인 문"),
			TEXT("1001호 옆 13조 보고(10-1)."),
			TEXT("종이 한가운데의 접힌 자국. 접힌 한쪽만 읽는다."),
			TEXT("벽에 그림자가 둘이면 그 작업등으로 비춘 채 두지 않는다. 다른 작업등을 그 문 쪽으로 돌려 비춘 뒤에 둔다."),
			{ UnchangedRuleId::TwoShadows }, { FName(TEXT("EV-10-N1")) });
		Add(TEXT("H10_TWO"), 10, TEXT("두 등으로 비춘 문"),
			TEXT("1007호 옆 13조 보고(10-2)."),
			TEXT("호수로 시작하지 않는 줄만. 등을 두 대 쓴 집의 결과."),
			TEXT("한 문 앞을 작업등 두 대로 비춘 채 두지 않는다. 한 대로만 비춘다."),
			{ UnchangedRuleId::OneLamp }, { FName(TEXT("EV-10-N2")) });
		Add(TEXT("H10_HAND"), 10, TEXT("받는 곳이 손으로 고쳐진 송장"),
			TEXT("1005호 옆 13조 보고(10-3)."),
			TEXT("보고에 붙은 송장 사본. 고친 호수로 간 줄이 그어졌는지, 인쇄된 호수에 둔 대원은 어땠는지."),
			TEXT("받는 곳이 손으로 고쳐져 있으면 인쇄된 호수에 둔다."),
			{ UnchangedRuleId::PrintedNumber }, { FName(TEXT("EV-10-N3")) });
		Add(TEXT("H10_NOTMINE"), 10, TEXT("13조 다음 번호의 보고 (17일차)"),
			TEXT("1003호 옆 보고(10-6), 회사 종이 11번."),
			TEXT("이 보고의 머리줄에 적힌 조. 그 조가 벽에 보고를 붙인 적이 있는가."),
			TEXT("10-6은 따르지 않는다. 그림자가 둘이면 다른 작업등으로 비춘 뒤에 둔다."),
			{}, { FName(TEXT("EV-10-M1")) }, 17);
		Add(TEXT("H10_ORDER"), 10, TEXT("회사 종이의 확인 순서 (17일차)"),
			TEXT("엘리베이터 앞 회사 종이 맨 아래, 게시판 2번, 그 옆 13조 쪽지."),
			TEXT("순서의 마지막 호수가 이 층에 있다고 적힌 호수인지."),
			TEXT("순서는 1008호까지만 따른다. 열째 문(1010)에는 아무것도 두지 않는다. 내 것 같은 상자는 문에도 카운터에도 두지 않고 들고 현관으로 나간다."),
			{ UnchangedRuleId::OwnBox }, { FName(TEXT("EV-10-03")), FName(TEXT("EV-10-L3")) }, 17);
		Add(TEXT("H78_NAILED"), 7, TEXT("종이를 찍었는데 다친다"),
			TEXT("공통 게시문 4번, 13조가 남긴 둘째 장(07-10)."),
			TEXT("찍은 종이가 무엇으로 벽에 붙어 있었는지. 둘째 장의 셋째 낱말마다."),
			TEXT("은색 못으로 박힌 종이는 찍지 않는다. 읽기만 한다."),
			{ UnchangedRuleId::NotNailed }, {});
		Add(TEXT("H7_SHORTCUT"), 7, TEXT("골목에 들어서다 다친다"),
			TEXT("7층 계단 문 옆 13조의 지도."),
			TEXT("들어선 길이 지도에 있는지. 바닥에 먼지가 있었는지."),
			TEXT("13조의 지도에 없는 길로는 들어서지 않는다. 7층 동쪽 집들은 8층을 거쳐 간다."),
			{ UnchangedRuleId::OffTheMap }, {});
		Add(TEXT("H78_FAKES"), 7, TEXT("같은 서식의 다른 말"),
			TEXT("벽의 보고마다 적힌 접수 번호와 조, 태블릿의 보고 접수 목록과 통행 기록."),
			TEXT("그 번호를 낸 조가 목록과 같은지. 그 조가 7층 이상에 들어왔는지. 적힌 시각에 그 대원이 어디 있었는지."),
			TEXT("목록과 번호나 조가 다른 보고, 목록에 없는 조의 보고, 적힌 시각에 그 대원이 다른 층에 있었던 보고는 이 층의 수칙이 아니다."),
			{}, { FName(TEXT("EV-7-C1")), FName(TEXT("EV-7-C2")), FName(TEXT("EV-8-C1")), FName(TEXT("EV-8-C2")), FName(TEXT("EV-8-M1")) });

		// How each place is met without being hurt at it: the sign was there at a door the player did
		// something at, or the thing happened while they stood on the floor. A bare name is a sign the delivery subsystem
		// notes (NoteSign) or an observation's condition that was "true"; "key=value" is an observation's condition with that
		// value, "key=*" with any. "entered" is all that can be asked where nothing tells whether the player met it: they
		// walked onto the floor on a day the thing was there
		const auto Met = [&Hints](const TCHAR* Id, std::initializer_list<const TCHAR*> Signs)
		{
			FUnchangedHint* Hint = Hints.FindByPredicate([Id](const FUnchangedHint& H) { return H.Id == Id; });
			check(Hint);
			for (const TCHAR* Sign : Signs)
			{
				FUnchangedHintSign& Spec = Hint->Signs.AddDefaulted_GetRef();
				FString Key, Value;
				if (FString(Sign).Split(TEXT("="), &Key, &Value))
				{
					Spec.Key = FName(*Key);
					Spec.Value = Value;
				}
				else
				{
					Spec.Key = Sign;
				}
			}
		};

		Met(TEXT("HM_CHIME"), { TEXT("doubleChime"), TEXT("chimes=2") });
		Met(TEXT("HM_CLIMB"), { TEXT("stairsAwake") });
		Met(TEXT("HM_FOLLOWER"), { TEXT("footstepsBehind") });

		Met(TEXT("H2_KNOCK"), { TEXT("entered") });
		Met(TEXT("H2_LIT"), { TEXT("doorLit") });
		Met(TEXT("H2_THIRD"), { TEXT("entered") });
		Met(TEXT("H2_PROBE"), { TEXT("probing") });
		Met(TEXT("H2_REPLY"), { TEXT("reply") });

		Met(TEXT("H3_BOARD"), { TEXT("entered") });
		Met(TEXT("H3_DARK"), { TEXT("lightsOut") });
		Met(TEXT("H3_LIT"), { TEXT("doorLit") });
		Met(TEXT("H3_MAT"), { TEXT("matWet") });
		Met(TEXT("H3_PAGES"), { TEXT("reads"), TEXT("readingHeard") });
		Met(TEXT("H3_GRASS"), { TEXT("grassSteps") });

		Met(TEXT("H4_OFFPLAN"), { TEXT("offPlan"), TEXT("onPlan=false") });
		Met(TEXT("H4_TWO404"), { TEXT("twin") });
		Met(TEXT("H4_LAMPS"), { TEXT("lampOut"), TEXT("lampsOut") });
		Met(TEXT("H4_SHOES"), { TEXT("shoesTurn"), TEXT("shoesOut") });
		Met(TEXT("H4_ONESHOE"), { TEXT("oneShoe") });
		Met(TEXT("H4_BLINK"), { TEXT("lampsBlinking") });
		Met(TEXT("H4_NOLABEL"), { TEXT("labelErased") });
		Met(TEXT("H4_406"), { TEXT("blankPlate") });
		Met(TEXT("H4_SILENT"), { TEXT("silentSteps") });

		Met(TEXT("H5_RIPPLE"), { TEXT("rippleDoor"), TEXT("ripples") });
		Met(TEXT("H5_BOARD"), { TEXT("evidence=EV-5-01"), TEXT("sillUnder") });
		Met(TEXT("H5_BOX"), { TEXT("floatingBox"), TEXT("box=*") });
		Met(TEXT("H5_TAKEN"), { TEXT("boxOnSill") });
		Met(TEXT("H5_PAPER"), { TEXT("floatingPaper"), TEXT("paper=*") });
		Met(TEXT("H5_PLATE"), { TEXT("plateMismatch") });
		Met(TEXT("H5_SILL"), { TEXT("fakeSill"), TEXT("sillLine=false") });
		Met(TEXT("H5_MIRRORED"), { TEXT("entered") });
		Met(TEXT("H5_SURGE"), { TEXT("swell"), TEXT("swell=*") });
		// H5_COPIES, like H6_TWINS, is met by reading any of its sheets

		Met(TEXT("H6_BOARDS"), { TEXT("evidence=EV-6-01"), TEXT("evidence=EV-6-02") });
		Met(TEXT("H6_SHELF"), { TEXT("shelf") });
		Met(TEXT("H6_RISE"), { TEXT("entered"), TEXT("waterOverLine") });
		// H6_TWINS has no sign of its own: it is met by reading any of its sheets (see GetListedHints)
		Met(TEXT("H6_TWOSHELVES"), { TEXT("fakeSill"), TEXT("lowShelf") });
		Met(TEXT("H6_TWO605"), { TEXT("twin"), TEXT("onPlan=false") });
		Met(TEXT("H6_FLOWER"), { TEXT("shelfFlower"), TEXT("tookShelfFlower=*") });
		Met(TEXT("H6_REFLECTION"), { TEXT("reflectionAway") });
		Met(TEXT("H6_NOLABEL"), { TEXT("labelErased") });

		// floors 7 and 8: their signs are not noted one by one yet; walking onto the floor on a day they are there is all
		for (const TCHAR* Id : { TEXT("H78_NAILED"), TEXT("H7_SHORTCUT"), TEXT("H7_LOOKBACK"), TEXT("H7_PRINTSBACK"), TEXT("H7_TWOROWS"), TEXT("H7_STAIR"), TEXT("H7_DOORPRINTS"), TEXT("H7_DARK"),
			TEXT("H7_GREEN"), TEXT("H8_LOOKDOWN"), TEXT("H8_BRIDGE"), TEXT("H8_SENDER"), TEXT("H8_BELL"), TEXT("H8_DOWN"), TEXT("H8_BLINK"), TEXT("H8_RUN") })
		{
			Met(Id, { TEXT("entered") });
		}
		// H7_BOARDS and H78_FAKES are met by reading their records
		for (const TCHAR* Id : { TEXT("H9_KNOCK"), TEXT("H9_PHOTO"), TEXT("H9_OTHERS"), TEXT("H9_WAYBILL"), TEXT("H9_STACK"), TEXT("H9_PEEK"), TEXT("H9_CAMWALK"), TEXT("H9_UNLISTED") })
		{
			Met(Id, { TEXT("entered") });
		}
		for (const TCHAR* Id : { TEXT("H10_CAR"), TEXT("H10_DARK"), TEXT("H10_CABLE"), TEXT("H10_KEEP"), TEXT("H10_TENTH"), TEXT("H10_NOSHADOW"), TEXT("H10_BOARD"), TEXT("H10_SHADOW"), TEXT("H10_TWO"), TEXT("H10_HAND"), TEXT("H10_NOTMINE"), TEXT("H10_ORDER") })
		{
			Met(Id, { TEXT("entered") });
		}

		return Hints;
	}

	const TArray<FUnchangedHint>& GetAll()
	{
		static const TArray<FUnchangedHint> Hints = Make();
		return Hints;
	}

	const FUnchangedHint* Find(FName Id)
	{
		return GetAll().FindByPredicate([Id](const FUnchangedHint& Hint) { return Hint.Id == Id; });
	}

	FName LostId(int32 FloorNumber)
	{
		return FName(*FString::Printf(TEXT("HX_LOST_F%d"), FloorNumber));
	}

	int32 LostFloor(FName Id)
	{
		const FString Name = Id.ToString();
		int32 Floor = 0;
		if (Name.StartsWith(TEXT("HX_LOST_F")))
		{
			LexFromString(Floor, *Name.Mid(9));
		}
		return Floor;
	}

	FString ShownName(FName Id)
	{
		if (IsLost(Id))
		{
			return LostName;
		}
		const FUnchangedHint* Hint = Find(Id);
		return Hint ? ShownName(*Hint) : FString();
	}

	FString TraceName(FName Id)
	{
		// the line about not knowing where is kept floor by floor, so its trace says which floor
		return IsLost(Id) ? FString::Printf(TEXT("%s · %d층"), LostName, LostFloor(Id)) : ShownName(Id);
	}
}
