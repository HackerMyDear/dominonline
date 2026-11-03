// Automation tests only; excluded from Shipping.
#if WITH_DEV_AUTOMATION_TESTS

#include "DominoTableProps.h"
#include "DominoTablePresentation.h"
#include "DominonlineInventoryTypes.h"
#include "Engine/StaticMesh.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDominoTablePropsRulesTest, "Dominonline.TableProps.Rules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDominoTablePropsRulesTest::RunTest(const FString& Parameters)
{
	EDominoTablePropSlot Slot;
	TestTrue(TEXT("Cola is a drink"), DominoTableProps::SlotForKey(TEXT("drink_cola"), Slot) && Slot == EDominoTablePropSlot::Drink);
	TestTrue(TEXT("Hookah slot"), DominoTableProps::SlotForKey(TEXT("prop_hookah_gold"), Slot) && Slot == EDominoTablePropSlot::Hookah);
	TestFalse(TEXT("Name style is not a table prop"), DominoTableProps::SlotForKey(TEXT("name_gold"), Slot));
	TestFalse(TEXT("Empty drink falls back to house tea"), DominoTableProps::MeshPathForKey(FString(), EDominoTablePropSlot::Drink).IsEmpty());
	TestTrue(TEXT("Empty snack shows nothing"), DominoTableProps::MeshPathForKey(FString(), EDominoTablePropSlot::Snack).IsEmpty());
	TestTrue(TEXT("Wrong-slot key shows nothing"), DominoTableProps::MeshPathForKey(TEXT("drink_cola"), EDominoTablePropSlot::Hookah).IsEmpty());

	// Every catalog key resolves to an imported mesh asset.
	for (int32 S = 0; S < (int32)EDominoTablePropSlot::Count; ++S)
		for (const FString& Key : DominoTableProps::KeysForSlot((EDominoTablePropSlot)S))
			TestNotNull(*FString::Printf(TEXT("Mesh for %s"), *Key),
				LoadObject<UStaticMesh>(nullptr, *DominoTableProps::MeshPathForKey(Key, (EDominoTablePropSlot)S)));
	TestNotNull(TEXT("House tea mesh"), LoadObject<UStaticMesh>(nullptr, *DominoTableProps::MeshPathForKey(FString(), EDominoTablePropSlot::Drink)));

	// One equipped item per slot, mapped by catalog id; other categories ignored.
	FDominonlineInventorySnapshot Snapshot;
	auto AddItem = [&Snapshot](const TCHAR* Id, const TCHAR* Key, const TCHAR* Category, bool bEquip)
	{
		FDominonlineCosmeticItem Item; Item.ItemId = Id; Item.ItemKey = Key; Item.Category = Category;
		Snapshot.Catalog.Add(Item);
		if (bEquip) { FDominonlineEquippedCosmetics E; E.Category = Category; E.ItemId = Id; Snapshot.Equipped.Add(E); }
	};
	AddItem(TEXT("a"), TEXT("drink_energy"), TEXT("drink"), true);
	AddItem(TEXT("b"), TEXT("drink_cola"), TEXT("drink"), false);
	AddItem(TEXT("c"), TEXT("prop_hookah_copper"), TEXT("smoking_prop"), true);
	AddItem(TEXT("d"), TEXT("name_gold"), TEXT("name_style"), true);
	const FDominoTablePropLoadout Loadout = DominoTableProps::FromInventory(Snapshot);
	TestEqual(TEXT("Equipped drink"), Loadout.Drink, FString(TEXT("drink_energy")));
	TestTrue(TEXT("No snack equipped"), Loadout.Snack.IsEmpty());
	TestEqual(TEXT("Equipped hookah"), Loadout.Hookah, FString(TEXT("prop_hookah_copper")));

	// Bots: deterministic per seed/seat, varied across seats, only valid keys.
	TestTrue(TEXT("Bot loadout stable"), DominoTableProps::ForBot(1, 42) == DominoTableProps::ForBot(1, 42));
	bool bVaried = false;
	for (uint32 Seed = 0; Seed < 20 && !bVaried; ++Seed) bVaried = !(DominoTableProps::ForBot(1, Seed) == DominoTableProps::ForBot(2, Seed));
	TestTrue(TEXT("Bot loadouts vary"), bVaried);
	for (uint32 Seed = 0; Seed < 50; ++Seed)
	{
		const FDominoTablePropLoadout Bot = DominoTableProps::ForBot(Seed % 4, Seed);
		for (int32 S = 0; S < (int32)EDominoTablePropSlot::Count; ++S)
		{
			const FString& Key = Bot.Get((EDominoTablePropSlot)S);
			TestTrue(TEXT("Bot key valid for its slot"), Key.IsEmpty() || DominoTableProps::KeysForSlot((EDominoTablePropSlot)S).Contains(Key));
		}
	}

	// Seats relative to the viewer.
	TestEqual(TEXT("Self is local"), (int32)DominoTableProps::RelativeSeat(2, 2), (int32)EDominoTableSeat::Local);
	TestEqual(TEXT("Next seat is left"), (int32)DominoTableProps::RelativeSeat(2, 3), (int32)EDominoTableSeat::Left);
	TestEqual(TEXT("Partner across"), (int32)DominoTableProps::RelativeSeat(2, 0), (int32)EDominoTableSeat::Across);
	TestEqual(TEXT("Invalid seat"), (int32)DominoTableProps::RelativeSeat(INDEX_NONE, 0), (int32)EDominoTableSeat::Count);

	// Table props sit on the top inside the table; hookahs on the floor outside it,
	// each prop on its own seat's side, and no two props share a spot.
	const float HalfX = 56.f * DominoTablePresentation::SizeScale, HalfY = 56.f * 1.3f * DominoTablePresentation::SizeScale;
	TArray<FVector> Spots;
	TArray<FBox2D> HookahFootprints;
	for (int32 Seat = 0; Seat < (int32)EDominoTableSeat::Count; ++Seat)
		for (int32 S = 0; S < (int32)EDominoTablePropSlot::Count; ++S)
		{
			const FVector P = DominoTableProps::Placement((EDominoTableSeat)Seat, (EDominoTablePropSlot)S).GetLocation();
			const bool bOnTable = FMath::Abs(P.X) < HalfX - 4.f && FMath::Abs(P.Y) < HalfY - 4.f;
			if (S == (int32)EDominoTablePropSlot::Hookah)
			{
				const bool bAlongX = Seat == (int32)EDominoTableSeat::Local || Seat == (int32)EDominoTableSeat::Across;
				const float TableClearance = bAlongX ? FMath::Abs(P.X) - HalfX : FMath::Abs(P.Y) - HalfY;
				const float ChairOffset = bAlongX ? FMath::Abs(P.Y) : FMath::Abs(P.X);
				TestTrue(TEXT("Hookah anchor is on the floor with table clearance"), P.Z == 0.f && TableClearance >= 20.f);
				TestTrue(TEXT("Hookah offset leaves room for the hose beside the chair"), ChairOffset >= 64.f);

				const auto HookahSlot = EDominoTablePropSlot::Hookah;
				const FTransform Transform = DominoTableProps::Placement(static_cast<EDominoTableSeat>(Seat), HookahSlot);
				FBox2D Footprint(ForceInit);
				for (const FString& Key : DominoTableProps::KeysForSlot(HookahSlot))
				{
					const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *DominoTableProps::MeshPathForKey(Key, HookahSlot));
					if (!Mesh) continue; // Asset existence is asserted above.
					const FBox Bounds = Mesh->GetBoundingBox().TransformBy(Transform);
					Footprint += FVector2D(Bounds.Min.X, Bounds.Min.Y);
					Footprint += FVector2D(Bounds.Max.X, Bounds.Max.Y);
				}
				for (int32 OtherSeat = 0; OtherSeat < HookahFootprints.Num(); ++OtherSeat)
				{
					const auto& Other = HookahFootprints[OtherSeat];
					const double GapX = FMath::Max3(0.0, Footprint.Min.X - Other.Max.X, Other.Min.X - Footprint.Max.X);
					const double GapY = FMath::Max3(0.0, Footprint.Min.Y - Other.Max.Y, Other.Min.Y - Footprint.Max.Y);
					const double Gap = FVector2D(GapX, GapY).Size();
					TestTrue(*FString::Printf(TEXT("Hookah seats %d and %d have >=45 cm between mesh footprints (%.1f cm)"),
						OtherSeat, Seat, Gap), Gap >= 45.0);
				}
				HookahFootprints.Add(Footprint);
			}
			else TestTrue(TEXT("Table prop on the top"), P.Z > 70.f && bOnTable);
			for (const FVector& Other : Spots) TestTrue(TEXT("Props do not overlap"), FVector::Dist2D(P, Other) > 12.f);
			Spots.Add(P);
		}
	TestTrue(TEXT("Local drink on local side"), DominoTableProps::Placement(EDominoTableSeat::Local, EDominoTablePropSlot::Drink).GetLocation().X < -30.f);
	TestTrue(TEXT("Across drink on across side"), DominoTableProps::Placement(EDominoTableSeat::Across, EDominoTablePropSlot::Drink).GetLocation().X > 30.f);
	return true;
}

#endif
