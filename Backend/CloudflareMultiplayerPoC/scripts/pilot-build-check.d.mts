export function checkConfig(
  path: string,
): Promise<{
  productionEntry: string;
  testImports: number;
  bundleBytes: number;
}>;
