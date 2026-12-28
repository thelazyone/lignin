# Heartwood - Fibre damage

Launch HeartwoodExport.exe beside inspect.hlsl, magnify.hlsl and the six compiled shaders (inspect, magnify, cuts, shade, fault and peel). Use this executable with the new shaders. Previous versions have a different parameter layout. build.cmd rebuilds the executable and shaders using Visual Studio 2022 Community and the Windows SDK.

## Model and export

Use the always-visible Seed slider (1 to 100). A fixed seed reproduces the same medium and fine warps, stock drift, weak fibre patches, pits and fault searches on the same renderer. Manual cut angles remain under your control. Core ring density ranges from 1 to 8. The local spacing at radius r is the nominal pitch divided by 1 + (density - 1) exp(-r / (0.16 R)), where R is the stem radius. The shader integrates this density to place rings. At the default 5x and 2 mm pitch, local spacing grows smoothly from 0.4 mm towards 2 mm.

Choose 1x, 3x, 5x or 10x relative to the 72 by 72 preview with 160 axial intervals. The fine live hull increases XY only. Export refines all three axes and uses a 768 by 768 peeling grid per end for 5x and 10x. The panel estimates triangle count from the live mesh orientations, file size from the 50-byte STL records, and time from the preview sampling time plus estimated per-voxel processing costs. RAM is an approximate working budget. Actual runtime, peak memory and file size depend on hardware, shape and fill.

Save binary STL writes coordinates in millimetres. STL does not store units. The export worker takes a snapshot, so edits affect only subsequent exports. Progress and cancellation are available in Model and export. Cancellation is checked between stages and batches. The temporary file is moved into place only on success. Unfilled exports stream groups of slices with a three-plane overlap. The optional fill needs the complete voxel field and can require several gigabytes at 10x. Try 3x or 5x for the first filled export.

## Export fill radius

Fill is disabled by default and never runs in the live preview. Increase this radius only when you want to close the deepest parts of narrow cracks during export.

The post-process computes the Euclidean clearance of air voxels in millimetres, then flood fills ball centres reachable from the outside with six-way connectivity. A second distance transform finds voids beyond their reach. An allowance of one grid step or 0.34 mm, whichever is greater, preserves shallow impressions. This can bridge intentional splits. It cannot guarantee printable thickness, watertightness or support-free geometry. 

## Pits and splits

Choose Manual to set the starting angle, count and tip radius at the selected end before peeling. Tip radius is a percentage from pith to rim. Propagation controls axial reach and can drive the cut through the diameter at high settings. Select Faults to restore the strain-based searches.

The viewer opens on the top end with two automatic fault searches, 14 passes and fill disabled. Use --grain for the unfilled preset with no splits. Use Home to see the full stick. Use --split for the fault preset. The Split button in the top toolbar compares before and after. The Split on switch in Pits and splits changes the geometry.

Each fault search tests 64 seeded candidates. The first targets the selected end, the second the side, the third the opposite end and the fourth another side region. Angle bias centres each angular search. Change Seed under Erosion and Weak spots to move the candidates. Strain is a dimensionless loading control. Each candidate compares restrained shrinkage against local toughness using ring resistance, fibre density, mismatch over five points along the grain and edge exposure. The strongest candidate in each search opens only above its threshold. This approximates fracture initiation without solving elasticity or moving the surrounding material.

Propagation grows a wedge inward and along the fibres in both directions from the fault. The first search can split the whole model. Try one search, 100% propagation and a 2.8 mm rim opening with the default seed and Fine hull. Narrow gaps can bridge on the sampled grid.

Peel passes advances both main ends on two 384 by 384 grids of fibre columns. Each pass reads the previous heights at four distances along each of eight directions and samples three positions along each fibre. Exposed rims and split lips recede faster. Sheltering slows wear inside recesses. Fibre wear scales each pass. Use Pits and splits to set 0 to 120 passes. Turn off Split on to isolate peeling. All columns can recede. Open shoulders are exposed to extra wear, while tall neighbours shelter recessed material. The outer wall clearance is estimated at the original cut. Set passes to zero to isolate ring erosion. The side and branch stubs retain their previous wear models. This local occlusion approximation cannot form undercuts within a single column.

Select Side and Shaded to inspect pits. Pit size variation increases the size and depth of occasional pockets along the fibres. Pit depth sets their depth scale. Both sliders enable weathering. Use Weak spots to change the seed, spacing and length.

Run HeartwoodExport.exe --cuts or use Branches and Cut length to move all stub ends together. Short cuts rotate toward the local trunk tangent and leave a small lip. Longer cuts become perpendicular to the branch axis.

The --side preset compares the original side on the left with the worn side on the right. The model uses neutral grey shading. Select Shaded for the entire worn face. Use Hardness to find weaker material (dark) and Depth to show the calculated local recession in mm (dark means more). The split uses the same surface sample and lighting for both halves. Turn off Erosion and Weathering separately to isolate each effect.

Use the mouse wheel over either view to zoom toward the pointer, up to 12x. Drag the close-up to pan. Left-drag the hull to rotate it, right-drag to pan it. Home resets the 3D camera. Fit view resets close-up zoom and pan. The section probe uses left drag, with right drag for panning.

## Wear

Erosion controls ring-dependent end wear and a lighter amount of radial wear. The outer ring pitch defaults to 2 mm. Spacing is controlled by Core ring density. Hard band defaults to 80% and can reach 90%. End erosion defaults to 0.23 mm and can reach 2 mm. The profile has a narrow smooth transition between a resistant plateau and a soft groove. Cap hardness and fault tests use finite patches in the two transverse material coordinates, with much slower changes along the fibre. There is no angular strength term on the end grain. Ends isolates the top, bottom and each branch cut. Turn on Split to inspect the relief without any wood pigment.

Select Erosion then Weak spots to inspect longitudinal weathering. Spot spacing and length control the material-space distribution of tapered weak bundles. Localisation at zero restores continuous fibre variation. Increasing it concentrates the wear into patches. Seed changes their deterministic locations. The local fibre label also varies across radial layers, so a gently drifting envelope can expose different bundles. Inside collars, strength is sampled in both directions along L. Side fibre wear scales the longitudinal grooves from 0 to 5 times the fibre wear setting. Pits have a separate depth. The side uses a local three-column approximation. At zero End erosion the central cut face stays flat away from cracks while rim and crack lip wear continue.

## Resolution and limitations

Fine hull has 216 by 216 by 164 scalar samples. Preview hull has 72 by 72 by 164. At 20 mm nominal diameter this gives transverse steps of 0.208 and 0.625 mm respectively. The axial step remains 0.625 mm at 100 mm length. Very narrow relief is filtered on the mesh and partially represented in shading. Zoom does not add triangles. Close-ups resample the underlying field at 1440 by 1440, with centred differences and downsampling to 720 by 720. Side is a front-facing height approximation. Its depth values are modelled local recession, not a metrology measurement. The inspector does not produce a print-certified mesh.

Run HeartwoodExport.exe --test for field, visibility, mesh, seed, hardness and zoom checks. See export-panel.png, grain-hard.png, grain.png and deep.png for rendered examples.

## Earlier versions
### Surface grain

Open HeartwoodContour.exe with contour.hlsl, contour.cso, details.hlsl and details.cso alongside it. Use --side to open the grain comparison with erosion and weathering off. 

In Side, compare Aligned and Gentle drift at the same slice height. Variation is the amplitude in material coordinates. Drift length stretches the axial waves. Radial offset shifts the mean cut, with negative values cutting inward. The boundary follows a smoothly varying growth value around and along the stem. The age field, ring phase and tensor at a fixed material point are independent of these settings. The changes are present in the geometry before either wear effect. The side wear rate uses the locally exposed band.

Grain colour and Plain shading switch display only. Side samples the field at the front intersection and approximates small wear as a depth shift. The small hull uses approximate colour at the envelope and cut planes. It omits fine fibre colouring. Use Section to inspect the actual field.

HeartwoodContour.exe --test checks inward and outward boundary changes, fixed interior frame and tensor, shading-only changes without remeshing, and prior checks. Compare drift.png, aligned.png, plain.png and crossing.png.

## Earlier versions
### End grain and fibres

Launch HeartwoodSurface.exe with surface.hlsl and surface.cso in the same folder. Use --ends to start on the top face, or --yz for a longitudinal slice.  Recompiling the shader can take several minutes.

Erosion starts on and Weathering starts off. Ends shows shaded relief on the top, bottom and each active stub. Side shows a front patch looking along X. Change Slice height to inspect a different region. Section returns to the probe, original outline and plane controls. The view and the two wear toggles are independent. Ring spacing and Dark band are in Stem.

End erosion sets the nominal soft-band loss. Ring resistance controls how much less the dark bands lose. Stem end heights sample growth phase at the original cut plane. Each stub uses distance from its own axis and its growth offset. A small uniform side allowance is based on the outermost ring. The end views show the isolated cut profiles without adjacent material or edge clipping.

Weathering adds light grooves based on a periodic angular density signal shared with section pigment. Fibre wear sets the scale. In the stem, the angle in material coordinates is constant along L. In each stub the angle is relative to the stub axis. At junctions the shader mixes local signals and samples strength three short steps along L in both directions. The result can lose contrast around junctions. No external noise mask drives wear.

Both effects run ten local updates on three neighbouring columns. Proud material wears faster. Sheltering reduces wear in recesses. This approximates exposure, without globally evolving the full surface or simulating mechanics. The section, probe and sampled hull use the worn boundary. The 2x supersampled relief previews show detail below the hull resolution. The Side preview uses front-surface displacement and can alias near silhouettes.

HeartwoodSurface.exe --test checks mesh and field invariants, retained material, unchanged top relief when weathering is enabled, and actual additional side removal. Example renders are top.png, bottom.png, stub.png, stub2.png, smooth.png, profile.png and fibres.png.

## Earlier versions
### Erosion

Open HeartwoodErosion.exe with erosion.hlsl and erosion.cso alongside it.  The viewer opens on Erosion. Toggle Erosion on and off at the same section. The blue outline marks the unworn surface. For end grain select YZ and move Slice height to 91 mm on the default 100 mm piece.

Soft wood depth (0 to 2.5 mm) is the nominal recession of unprotected material in field coordinates. Ring resistance increases the cost of crossing the dark latewood bands. Fibre variation changes the strength of neighbouring bundles along the stem. Patchiness modulates exposure with two scales of spatial noise. Set Fibre variation and Patchiness to zero to isolate ring-dependent wear. Also set Ring resistance to zero for a uniform baseline.

The shader evaluates a static wear approximation on the existing growth field. The side integrates dark band thickness in ring phase, while exposed ends use local hardness. The worn boundary clips both the probe and the marching cubes surface without changing the surviving material frame. The field is not an exact distance function. Actual recession can vary, and the coarse hull can miss narrow grooves. This is a preview, with no brush or manufacturing validation.

HeartwoodErosion.exe --test checks zero-depth identity, removal only, increased material retention with ring resistance, and the earlier field checks. See fresh.png, erosion.png and end.png.

## Earlier versions
### 3D grain

Open HeartwoodExport.exe next to grain.hlsl and grain.cso.  The pixel shader is precompiled for startup speed. A newer HLSL source overrides the cache.

Length (30 to 200 mm) and nominal diameter (8 to 40 mm) are under the hull. The slice height and branch origins track relative length. Stub radii, cut distances and junction widths scale with diameter. Stem taper, ellipticity, deformation and stubs affect measured widths. Short, thick stems can intersect side limbs at the end cuts. The hull uses a fixed sample count with variable XYZ voxel spacing, so small details may alias on larger pieces.

Medium and fine warp now displace all three coordinates of the stem using rotated 3D Perlin gradient noise with 3.2 and 1.05 mm lattice spacing. Displacement fades to zero at the stem pith. Both warps feed the numerical gradients used for the material frame. Branch axes retain their independent growth fields. Set both warps to zero for the base field.

HeartwoodExport.exe --test includes checks of the four extreme dimension combinations. grain.png shows the defaults. tilt.png shows a 120 by 26 mm stem without side limbs at maximum warps.

## Previous viewers
### Section and hull

Launch HeartwoodHull.exe beside hull.hlsl. The shader compiles on startup.  Pass --yz for a longitudinal section on launch.

Drag the section to sample the material frame. Drag the hull to turn it independently and use Home to reset the camera. Slice line marks the intersection of the entire cutting plane with the exterior, including parts beyond the 30 mm section window. The preview shows the full 100 mm stem.

Stem contains the original controls plus Medium warp and Fine warp. These pairs of transverse shears add approximately 2.6 to 2.9 mm and 0.85 to 0.94 mm transverse wavelengths in material coordinates. They vary along Z, preserve the pith, and affect the gradients used to construct the frame. Set both to zero to recover the earlier field. Branches switches to the limb settings.

The GPU evaluates the same clipped growth mask used by the section on a dense 72 by 72 by 164 lattice with 0.625 mm spacing. hull.hpp extracts triangles by marching cubes, connecting edge intersections on each face and resolving four-crossing faces by the centre sign. The CPU uploads triangles and interpolated field gradients to Direct3D. Changes to shape parameters invalidate the mesh. The camera, probe, cutting plane and display styles reuse it. The hull is a coarse visual preview. Submillimetre detail can be lost or aliased.

HeartwoodHull.exe --test writes viewer.bmp, slice.bmp and yz.bmp. The checks cover the field, both warp controls, mesh caching, hull bounds under extreme deformation and slice line visibility in both preset planes. See viewer.png for the default view.

## Earlier versions
### Branch junctions

Run HeartwoodBranches.exe beside branches.hlsl. Use --yz to start in a lengthwise slice. The older viewers still use their original shaders.

Select Branches in the right panel. Set count to zero for the unbranched reference or add up to four limbs in order at Z = 40, 52, 68 and 21 mm. Radius scales them together. Azimuth rotates the group around Z, with 90 degrees pointing the first limb along +Y. Elevation is measured above XY. Junction blend sets the smooth minimum width in growth coordinates. Stem switches back to the original controls. Both tabs retain their values.

At the default 46 mm height try YZ and L for the lengthwise view, then XY to see the knot. The 30 mm window shows part of the stem. Move the height slider to reach the other junctions.

## Branched field

The stem uses the material coordinates below. Each side branch is a straight ray from the bent pith, with growth coordinate 10 - radius + distance to ray. A polynomial smooth minimum merges each branch with the previous growth field. The derivative weight blends the growth gradients and axial directions. R is the normalized gradient, L is the blended direction projected into the ring tangent plane, and T is L cross R. A separate plane clips each stub at a horizontal reach of 13 mm. It does not redirect the fibres. The tensor is a procedural orientation model, with shared branch controls and no parent taper response. The pith has no unique radial direction.

HeartwoodBranches.exe --test writes slice.bmp and yz.bmp. It also checks all four branch perturbations, 68 nearby frame and tensor samples, and an unchanged distant point. See branches-slice.png and branches-yz.png for example renders.

## Original rotating viewer
Run HeartwoodSections.exe beside sections.hlsl. The Windows application compiles the HLSL on startup. The current build targets HeartwoodInspect. Direct3D 11 hardware is preferred, with Windows software rasterization as fallback. No Python, browser, or volume allocation is required.

Choose XY for the original cross-section or YZ for a lengthwise cut. Rotation about Y runs from -90 to +90 degrees, with YZ at zero and XY at +90. Screen up is always +Y. Pivot X moves the rotation axis sideways. Slice height moves it along Z. Probe coordinates and the tensor stay in world XYZ, and the directional lines project onto the active plane. Launch with --yz to start in YZ. The legacy Heartwood.exe uses wood.hlsl. The updated viewer uses sections.hlsl.

The section spans 30 mm, with Z from 0 to 100 mm. Drag the probe or the sliders. Overlay lines show projections onto the slice. Fibre tilt always maps the magnitude of the XY projection of L to colour, saturating at asin(1/3). Dark band is a fraction of nominal pitch. Ring spacing is in material coordinates, not a guarantee of physical feature size.

## Field
material(p) removes the moving centre, twist, taper and ellipticity, then applies a smooth 2D distortion varying with height. Call its components u and v. Fibres follow constant (u,v). Growth surfaces are contours of rho = length(u,v). The branch mask is rho <= 10 mm. The monotone phase remapping changes the displayed ring spacing without changing the normals.

- L = normalize(grad u cross grad v)
- R = normalize(u grad u + v grad v)
- T = L cross R
- A = L L^T + 0.5 R R^T + 0.25 T T^T

Shader derivatives use centred differences with a 0.005 mm half-step. Rows of the frame are L,R,T in world coordinates. Tensor rows and columns are X,Y,Z. The eigenvalues distinguish directions for inspection only. At rho < 0.0001 mm only L is meaningful. This is one continuous branch with no knots, mechanics, cracks or mesh extraction.

HeartwoodSections.exe --test runs offscreen, writes slice.bmp and yz.bmp and exits with zero on success. It checks rendered contrast, 200 samples for frame orthonormality, orientation and tensor eigenpairs, and the pith location and 13 rotated probes against equivalent XY samples. The fixed 720 px viewport reads back to a desktop bitmap on edits. No performance benchmark has been run.













