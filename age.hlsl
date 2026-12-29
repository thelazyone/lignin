#include "inspect.hlsl"
// x is a truncated signed distance in voxels. y is susceptibility of
// the bundle, including damage inherited from the preceding pass.
// Sample a bundle on the middle circle of its own soft interval.
// Compress radial distance and taper both ends before the hard bands.
// Each ring has a separate seed. No angular seam or shared radial spoke.
float bundleRate(float2 uv,float h,float chart,float3 ring,float soft){
    float gap=max(.0001,ring.y-hardWidth);
    float t=(ring.x-hardWidth)/gap;
    float window=smoothstep(0,.23,t)*smoothstep(0,.23,1-t);
    float3 key=float3(.37,.71,.17)*(seed+37*chart);
    float2 r=float2(.8*uv.x-.6*uv.y,.6*uv.x+.8*uv.y);
    float3 narrow=noise3(float3(r*1.63,h*.064)+key.yzx);
    float weak=saturate(.40+.35*narrow.x);
    float rate=.058+.22*soft+sideWear*.60*weak*weak*(.26+.26*soft);
    float streak=smoothstep(.22,.69,narrow.x+.16*narrow.y);
    rate+=sideWear*.54*streak*streak;
    window*=smoothstep(.35,1.4,gap/voxelPitch);
    // These sparse faults are continuous across growth boundaries.
    // Even a hard band can contain a weak bundle. Ring-specific defects
    // below are an additional population in the soft interval.
    float3 flaws=noise3(float3(r*1.94/spotSpacing,h*1.47/spotLength)+key.zxy+17.6);
    float fault=smoothstep(.22-.09*pitSpread,.66,flaws.x+.20*pitSpread*flaws.y);
    rate+=pitDepth*(.88+.64*soft)*fault*fault*(.70+.30*spotStrength);
    if(window<=0)return rate;
    float2 dir=uv/max(.0001,length(uv));
    float2 mid=uv-dir*((t-.5)*gap*.89);
    float3 coord=float3(mid*2.15/spotSpacing,h/spotLength);
    float3 group=noise3(coord+key+ring.z*float3(8.13,3.54,6.17));
    float spread=pitSpread*(.28*group.z+.12);
    float defect=smoothstep(.07,.69,group.y+spread);
    float strength=lerp(1,clamp(.87+1.35*group.z,.18,1.8),spotStrength);
    float loss=sideWear*.53*saturate(.4+.9*group.x)+pitDepth*defect*defect*1.95;
    return rate+window*strength*loss;
}

#ifdef LIGNIN_MAKER
Texture3D<float> partDistance:register(t3);
#endif
RWTexture3D<float2> nextWood:register(u0);
[numthreads(8,8,4)]
void seedCS(uint3 id:SV_DispatchThreadID){
    uint w,h,d;nextWood.GetDimensions(w,h,d);
    float3 p=(float3(id)+.5-.5*float3(w,h,d))*voxelPitch+float3(0,0,exportPitch>0?weatherCentre:.5*stemLength);
#ifdef LIGNIN_MAKER
    float shape=partDistance.Load(int4(id,0));
    if(shape>1.5*voxelPitch){nextWood[id]=float2(1.5,0);return;}
    // Work on a grid local to the part. Board.xy places it in log space.
    p.xy+=board.xy;
#endif
    float2 uv=material(p);
    Growth g=growth(p,uv,0,0);
#ifdef LIGNIN_MAKER
    float sd=sideCuts(p,max(shape,length(p.xy)-stemRadius));
#else
    float sd=beforePeeling(p,uv,g);
#endif
    if(sd>1.5*voxelPitch){nextWood[id]=float2(1.5,0);return;}
    sd+=growthLoss(g);
    float3 ring=ringAt(g.age);float soft=1-resistance*ringHard(ring,.36*voxelPitch);
    float rate=bundleRate(g.fibres,p.z,0,ring,soft);
    [loop]for(int i=0;i<int(count);i++){
        float4 weights=i<4?g.firstFour:i<8?g.middleFour:g.lastFour;
        float weight=weights[i&3];
        if(weight<=0)continue;
        float3 v=p-roots[i].xyz,axis=limbs[i].xyz;
        rate=lerp(rate,bundleRate(limbUV(v,axis),dot(v,axis),i+1,ring,soft),weight);
    }
    nextWood[id]=float2(clamp(sd/voxelPitch,-1.5,1.5),rate);
}

// Spread only strong defects once, before exposure is evaluated.
// The shoulder falls off with distance in mm. Never dilate the solid.
[numthreads(8,8,4)]
void widenCS(uint3 id:SV_DispatchThreadID){
    float2 cell=wood.Load(int4(id,0));
    if(cell.x<1.49){
        uint w,h,d;wood.GetDimensions(w,h,d);
        float3 texel=1./float3(w,h,d);
        float3 origin=(float3(id)+.5)*texel;
        float peak=cell.y;
        [loop]for(uint i=0;i<27;i++){
            if(i==13)continue;
            float3 a=float3(i%3,(i/3)%3,i/9)-1.;
            float3 stepUV=normalize(a)*texel*(pitRadius/voxelPitch);
            float nearRate=wood.SampleLevel(linearClamp,origin+.50*stepUV,0).y;
            float farRate=wood.SampleLevel(linearClamp,origin+stepUV,0).y;
            peak=max(peak,max(nearRate-.13,farRate-.62));
        }
        // Keep ordinary grain intact. Include weak bundles inside hard rings.
        cell.y=lerp(cell.y,peak,smoothstep(.86,1.52,peak)*saturate(pitRadius/voxelPitch));
    }
    nextWood[id]=cell;
}

[numthreads(8,8,4)]
void peelCS(uint3 id:SV_DispatchThreadID){
    int3 q=int3(id);
    float2 here=wood.Load(int4(q,0));
    nextWood[id]=here;
    float v=here.x;
    if(v>=1.49)return;
    // Estimate visibility at the zero crossing, not at the voxel centre.
    // Neighbours on the same flat face should see the same half-space
    // regardless of the face's sub-voxel position.
    float3 outward=0,gradient=0;
    [unroll]for(int k=0;k<3;k++){
        int3 a=int3(k==0,k==1,k==2);
        float plus=wood.Load(int4(q+a,0)).x,minus=wood.Load(int4(q-a,0)).x;
        outward[k]=.5*(plus-minus);
        gradient[k]=max(0,max(plus,minus)-v);
    }
    float slope=length(gradient);
    if(slope<.0001)return;
    uint w,h,d;wood.GetDimensions(w,h,d);
    float3 texel=1./float3(w,h,d);
    float3 normal=outward*rsqrt(max(.0001,dot(outward,outward)));
    float3 origin=(float3(id)+.5-normal*v)*texel;
    float residual=wood.SampleLevel(linearClamp,origin,0).x;
    origin-=normal*clamp(residual,-.55,.55)*texel;
    float visibility=0;
    float reach=clamp(2.35/voxelPitch,4.,11.);
    // Paired rays cover the whole sphere. Keep the most obstructed
    // sample along each ray so a wall shields the air behind it.
    [loop]for(uint i=0;i<27;i++){
        if(i==13)continue;
        float3 a=float3(i%3,(i/3)%3,i/9)-1.0;
        float3 ray=normalize(a)*texel;
        float nearD=wood.SampleLevel(linearClamp,origin+ray*1.35,0).x;
        float midD=wood.SampleLevel(linearClamp,origin+ray*(.50*reach),0).x;
        float farD=wood.SampleLevel(linearClamp,origin+ray*reach,0).x;
        float horizon=min(nearD/1.35,min(2*midD,farD)/reach);
        visibility+=smoothstep(-.16,.16,horizon);
    }
    float air=visibility/26;
    // At 50% visibility only weak bundles initiate pits. Once a pit
    // opens its floor loses sky and the adjacent shoulders round over.
    float crown=smoothstep(.529,.674,air);
    float shelter=exp2(-(11+9*shield)*max(0,.5-air));
    float weak=smoothstep(.53,1.86,here.y);
    float wear=here.y*(.001+.089*weak)+crown*(.52+1.42*here.y);
    float velocity=wear*shelter*weatherDepth/voxelPitch;
    float stepSize=min(.48,velocity)*min(1.18,slope);
    // Only extend the distance band into buried wood. Never move a
    // surface merely to match the largest neighbouring distance.
    float moved=v+stepSize;
    if(v<-.80)moved=max(moved,min(-.80,v+max(gradient.x,max(gradient.y,gradient.z))-1));
    float damage=.052*weak*shelter*(.2+crown)*saturate(1-here.y/3);
    nextWood[id]=float2(min(1.5,moved),here.y+damage);
}
