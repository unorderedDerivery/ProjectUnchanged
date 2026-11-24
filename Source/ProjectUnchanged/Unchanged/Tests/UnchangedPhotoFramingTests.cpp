#include "Misc/AutomationTest.h"
#include "UnchangedPhotoFraming.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnchangedPhotoFramingTest, "ProjectUnchanged.Delivery.PhotoViewfinder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FUnchangedPhotoFramingTest::RunTest(const FString& Parameters)
{
	// a picture 48 degrees up and down from its middle at 16:9, as floor 9's delivery photo is
	const double High = FMath::Tan(FMath::DegreesToRadians(48.0));
	const double Wide = High * 16.0 / 9.0;
	using UnchangedPhotoFraming::Roughly;
	using UnchangedPhotoFraming::ParcelSlack;

	TestTrue(TEXT("straight ahead is in the picture"), Roughly(FVector(100.0, 0.0, 0.0), Wide, High));
	TestTrue(TEXT("just inside the top edge"), Roughly(FVector(100.0, 0.0, 100.0 * High - 1.0), Wide, High));
	TestFalse(TEXT("just past the top edge"), Roughly(FVector(100.0, 0.0, 100.0 * High + 1.0), Wide, High));
	TestFalse(TEXT("past the side edge"), Roughly(FVector(100.0, 100.0 * Wide + 1.0, 0.0), Wide, High));
	TestFalse(TEXT("behind the camera"), Roughly(FVector(-100.0, 0.0, 0.0), Wide, High));
	TestTrue(TEXT("a box a little under the bottom edge still counts"), Roughly(FVector(100.0, 0.0, -100.0 * High * 1.1), Wide, High, ParcelSlack));
	TestFalse(TEXT("a box well under the bottom edge does not"), Roughly(FVector(100.0, 0.0, -100.0 * High * 1.3), Wide, High, ParcelSlack));
	TestFalse(TEXT("no picture takes no photo"), Roughly(FVector(100.0, 0.0, 0.0), 0.0, 0.0));

	// As measured in the game: eyes 152 up and 110 from the door, the number 180 up on it, the box's middle 10 up and
	// 22 out from it. Both are in a picture aimed anywhere from a little under level down to thirty degrees
	const FVector Number(105.0, 0.0, 180.0);
	const FVector Box(88.0, 18.0, 10.0);
	for (const double Pitch : { -30.0, -19.0, -8.0 })
	{
		const FTransform View(FRotator(Pitch, 0.0, 0.0), FVector(0.0, 0.0, 152.0));
		TestTrue(*FString::Printf(TEXT("number in the picture at pitch %.0f"), Pitch), Roughly(View.InverseTransformPosition(Number), Wide, High));
		TestTrue(*FString::Printf(TEXT("box in the picture at pitch %.0f"), Pitch), Roughly(View.InverseTransformPosition(Box), Wide, High, ParcelSlack));
	}
	// aimed at the number alone, the box at the foot of the door is out of it; aimed at the box alone, the number is
	{
		const FTransform Up(FRotator(15.0, 0.0, 0.0), FVector(0.0, 0.0, 152.0));
		TestFalse(TEXT("box out of a picture aimed at the number"), Roughly(Up.InverseTransformPosition(Box), Wide, High, ParcelSlack));
		const FTransform Down(FRotator(-58.0, 0.0, 0.0), FVector(0.0, 0.0, 152.0));
		TestFalse(TEXT("number out of a picture aimed at the box"), Roughly(Down.InverseTransformPosition(Number), Wide, High));
	}
	return true;
}

#endif
