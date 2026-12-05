export type TableProps = { drink: string; snack: string; hookah: string };
export const tablePropsHeader = "X-Domino-Table-Props";

// Mirrors DominoTableProps::SlotForKey in the Unreal server.
const drinks = new Set([
  "drink_classic_tea", "drink_lemon_tea", "drink_ayran", "drink_turkish_coffee",
  "drink_cola", "drink_orange_soda", "drink_energy",
]);
const snacks = new Set([
  "snack_sugar_bowl", "snack_semichka", "snack_nuts", "snack_lokum",
  "snack_new_year_shekerbura", // seasonal item with its own table mesh (Yeni il 2027)
]);
const hookahs = new Set(["prop_hookah_classic", "prop_hookah_copper", "prop_hookah_gold", "prop_hookah_royal"]);

function slotKey(key: unknown, keys: ReadonlySet<string>): string {
  return typeof key === "string" && key.length <= 64 && keys.has(key) ? key : "";
}

export function sanitizeTableProps(input: Partial<Record<keyof TableProps, unknown>> = {}): TableProps {
  return {
    drink: slotKey(input.drink, drinks),
    snack: slotKey(input.snack, snacks),
    hookah: slotKey(input.hookah, hookahs),
  };
}
