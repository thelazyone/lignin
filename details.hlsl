// A dedicated detail pass allows a more thorough ray search around tangencies.
#define DETAIL_PASS
#include "contour.hlsl"
float4 detailPS(float4 pos:SV_Position):SV_Target {
    return relief((pos.xy/size-.5)*float2(30,-30)*max(.62,scaleXY));
}
