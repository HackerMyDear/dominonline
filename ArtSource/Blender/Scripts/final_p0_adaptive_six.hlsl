// Proposed cosmetic V2 six-pattern rotation. Connected ONLY to WPO.
// Inputs: Enabled/Row/Column (CPD 0/1/2), PreviousFrame (PreviousFrameSwitch).
// The original 24-sided disc, authored dimensions, opacity and dark ink remain.
// Requires ordinary non-instanced StaticMeshComponent pips with a centered mesh.
if (Enabled < 0.5)
{
    return float3(0, 0, 0);
}

bool bPrevious = PreviousFrame > 0.5;
float3x3 LocalToWorld = bPrevious
    ? GetPreviousLocalToWorld3x3(Parameters)
    : GetLocalToWorld3x3(Parameters);
float3 AxisX = LocalToWorld[0];
float3 AxisY = LocalToWorld[1];
float LengthX = length(AxisX);
float LengthY = length(AxisY);
if (LengthX < 1e-8 || LengthY < 1e-8)
{
    return float3(0, 0, 0);
}
AxisX /= LengthX;
AxisY /= LengthY;
// Recover the owner scale from the unchanged six component diameter scales.
float OwnerScaleX = LengthX / 0.0058;
float OwnerScaleY = LengthY / 0.0070;

// Derive the pivot from the vertex itself. This also handles a moving tile's
// previous-frame transform, unlike the current ObjectPositionWS uniform.
float3 VertexOffset = mul(Parameters.PositionPrimitiveSpace, LocalToWorld);
float3 Center = Parameters.WorldPosition - VertexOffset;
float3 HalfCenter = Center
    - AxisX * (Row * 0.86 * OwnerScaleX)
    - AxisY * (Column * 0.682 * OwnerScaleY);
float4x4 WorldToClip = bPrevious
    ? ResolvedView.PrevTranslatedWorldToClip
    : ResolvedView.TranslatedWorldToClip;
float4 X0 = mul(float4(HalfCenter - AxisX * (0.5 * OwnerScaleX), 1), WorldToClip);
float4 X1 = mul(float4(HalfCenter + AxisX * (0.5 * OwnerScaleX), 1), WorldToClip);
float4 Y0 = mul(float4(HalfCenter - AxisY * (0.5 * OwnerScaleY), 1), WorldToClip);
float4 Y1 = mul(float4(HalfCenter + AxisY * (0.5 * OwnerScaleY), 1), WorldToClip);
if (min(min(X0.w, X1.w), min(Y0.w, Y1.w)) <= 0.001)
{
    return float3(0, 0, 0);
}
float2 PixelScale = 0.5 * View.ViewSizeAndInvSize.xy;
float PixelsX = length((X1.xy / X1.w - X0.xy / X0.w) * PixelScale);
float PixelsY = length((Y1.xy / Y1.w - Y0.xy / Y0.w) * PixelScale);
float CurrentSmallAxis = min(PixelsX * 0.58, PixelsY * 0.70);
// Blend only inside the far compressed range. Interpolation between two
// contained layouts avoids a discontinuous 90-degree change during look input.
float Adapt = (1.0 - smoothstep(2.0, 2.4, CurrentSmallAxis))
    * (1.0 - smoothstep(0.64, 0.72, PixelsX / max(PixelsY, 1e-6)));
if (Adapt <= 0.0)
{
    return float3(0, 0, 0);
}

// Rotate the six centers and ellipse by +90 degrees about the half center.
// No change to pip number, tile transform, half center or physical ink area.
float VertexX = dot(VertexOffset, AxisX) / OwnerScaleX;
float VertexY = dot(VertexOffset, AxisY) / OwnerScaleY;
float OldX = Row * 0.86 + VertexX;
float OldY = Column * 0.682 + VertexY;
// The convex interpolation stays within the same half. Transitional ink area
// is (1-Adapt)^2+Adapt^2 of the endpoint area (minimum .5); six marks remain.
return Adapt * (AxisX * ((-OldY - OldX) * OwnerScaleX)
     + AxisY * (( OldX - OldY) * OwnerScaleY));
