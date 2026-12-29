# Lignin - Fibre damage

Launch Lignin.exe beside inspect.hlsl, magnify.hlsl and the eight compiled shaders (inspect, magnify, cuts, shade, fault, seedCS, widenCS and peelCS). Use this executable with the new shaders. Previous versions have a different parameter layout. build.cmd rebuilds the executable and shaders using Visual Studio 2022 Community and the Windows SDK.

## Lignin Maker

Choose **Maker** in Lignin to start with the current saved trunk settings, or run LigninMaker.exe directly. Build both programs with build.cmd. After the shared shaders are built, maker.cmd rebuilds just Maker and maker.cso. Keep the programs and shaders in the same directory.

Open or drop one or more closed binary or ASCII STLs in millimetres. **Add STL** keeps existing pieces. Maker preserves file coordinates, so files authored at the same origin may overlap. Each edge-connected solid becomes a part. Open or non-manifold edges must be repaired before import. Select a piece in either view or in the part list. Drag to orbit, right-drag to pan and scroll to zoom.

- **Input scale** defaults to 15%. Maker divides the imported dimensions by 0.15 for processing and multiplies by 0.15 when placing the result back in the assembly. Only material removal changes the intended dimensions. This control is independent of Lignin's regular STL export percentage.
- Maker fits an oriented box and takes its longest axis as the fibre direction. Each seed selects a position in a cylindrical log with diameter 2.7 times the cross-section diagonal. The log supplies the preset's growth rings, warps and branch structure. The imported solid defines the cut shape. Tip, end chop and split settings are excluded.
- **Coverage** limits how much of the projected footprint can fall outside the log before cuts and weathering. 100% encloses all vertices. Lower settings use a 192 by 192 projected footprint estimate. Even at 50% the piece may be entirely inside.
- A checked control edits the shared value. Uncheck to copy that value to the selected part. Recheck to restore the current shared value. **Reroll** changes only that part's seed. Enter a known seed and press **Set** to reproduce a placement with the same settings. **Load preset** replaces the shared wood settings and keeps overrides. Maker selections and overrides last for the current session.
- The preview and export use separate bounded sampling grids. **Export assembly STL** regenerates each piece at finer resolution, removes disconnected shells below 0.1% of the largest shell's area, and targets 60,000 triangles per piece. The export keeps the source assembly coordinates. Progress advances after each part.

For the shield regression, place the four-part shield fixture beside the executable as maker-input.stl. Run LigninMaker.exe --test and --test-ui from that directory. The latter exercises selection, reroll, local cuts and export to maker-assembly.stl.

## Presets

Presets > Save preset as stores the current model, seeds, camera, cut, weathering and export settings in a named .lignin file. Load preset restores that snapshot. Editing a loaded preset updates only the autosaved session. Choose another name to keep both.

## Sawmill

Open Sawmill from the menu bar. The section shows the parent growth field before trimming or weathering. Drag to redraw the selected rectangle and right-drag to reposition it. Ctrl-drag adds an independent rectangle. Overlap is allowed. The selector switches between planks. The selected rectangle is teal and the others are brown. Edit width, thickness, centre and rotation for a precise cut. The slider changes the section height. The straight cut spans the full length.

Live edges widens the rectangle beyond the stock. For a single natural edge, extend one side outside the trunk. Next knot visits an embedded branch. Face knot aligns the broad face with that branch and moves the saw plane through its axis. Apply plank opens the face in Side view. Restore trunk removes the saw planes.

The plank is the intersection of the tree and saw planes before peeling. A very thin or off-centre cut can break into disconnected pieces, especially with bends, pointing, heavy weathering or other seeds. Check the preview and exported mesh. Batches reuse the same rectangle in world coordinates.

Export all planks opens the export dialog directly. Choose the first seed and seed count to write a separate STL per plank per seed. The estimate uses the selected plank as a representative sample. Apply plank retains the list for sessions and presets and opens the selected plank. Cancel discards unapplied changes. Run Lignin.exe --test-planks for an overlapping two-plank, two-seed export check.

The branch and trunk are joined in growth coordinates with a smooth minimum before evaluating rings, hardness and weathering. The parent fibre coordinates bend laterally and radially over several branch radii. The tensor's longitudinal axis follows the derivative of this same map, and the wear simulation samples its weak bundles. The join weights blend branch and stem contributions near the pith. At a degenerate radial direction the transverse tensor eigenvalues converge.

Run Lignin.exe --test-sawmill for the seed, oriented cut, live edge, preset round trip and knot preview checks.

## Session and trim

The viewer saves model settings, trim, camera, selected panel and export options in lignin.ini beside the executable after a short pause and on close. Normal launches restore this file. It is local and ignored by Git. To make a session the project default, copy its contents into defaults.ini. Reset reloads those defaults. The last session takes precedence at startup. Tests and export workers leave the session alone.

Length ranges from 30 to 500 mm. Branches accepts zero to twelve stubs. Select a numbered end for its close-up.

Chop affects both ends. Point affects the top. Select Chop or Point to see its controls. Use the adjacent On or Off buttons to toggle each operation separately. Both off leaves a flat end. Both on runs Chop, weathering, Point and then Cut wear. A steep point can remove all traces of an earlier shallow chop. To see both, try one through cut about 8 mm deep with a 90 degree tip on 20 mm stock.
Chop removes material before heavy weathering, so both levels and the step between them age together. Through cut removes everything beyond a straight line across the end. Rim chip removes a shallow piece with sides aimed at the pith. A short back edge limits its reach to 10–46% of the nominal radius. Bite width adjusts the opening and reach together. Through cut uses the same slider to move the chord. Chop depth, Hits, Variation and Chop seed control the strikes.

Point cuts three to twelve angled faces after weathering. Tip angle is the included angle in degrees. Cut wear applies one shallow finishing pass to the point and defaults to 35%. Miscuts places strikes at seeded heights along the taper. Each strike has its own seeded azimuth around the stem and can land on a ridge between facets. Each entry climbs towards the pith more gently than the main facet, then steepens into an almost vertical fracture. Higher values introduce shorter strikes farther up the point. Each break runs into the sloping facet before reaching the pith. Cut wear removes weak fibres from the fresh faces and gives extra wear to exposed seams, including when ring erosion is off. Misalignment offsets the planes and leaves a tilted, blunted tip. These controls start at zero. Point seed and Variation are independent of Chop. Changing the point reuses the aged volume. Chop depth is limited to 44% of stem length per end. Point depth is limited to 72%.

## Cuts

Cuts follows Trim in the panel. Cut count starts at zero to preserve older sessions. Choose up to 24 marks along the stem. One slope has a steep stop and a diagonal ramp to the surface. V notch cuts a ramp on either side. Mixed selects a profile per cut. Depth and Ramp length are in millimetres. Max tilt bounds the angle across the stem. Variation affects depth and ramp size. Cut seed changes the positions and profiles independently of the wood. Increasing count keeps the existing marks in place.

Select Next cut to turn the side view and hull toward successive marks. Select the numbered button to return to the current mark. Depth is measured from the unweathered stem and capped to protect the core. Branches, old chops and splits can intersect cuts. The cuts enter the same volume as old chops, so the peel passes can round their exposed lips and shelter the recesses. Final pointing can remove a mark near the end.

Chop applies to both ends before weathering. Each end gets its own strike pattern from the chop seed. Point still affects only the top after weathering.

## Model and export

In Erosion > Weak spots, Pit widening spreads strong defects into neighbouring fibres before peeling. Set it to 0 mm for the original profile. Spot spacing controls where defects occur.

STL output size defaults to 10% for both single files and batches. Set 100% for model dimensions or up to 1000% to enlarge. This multiplies only the final vertex coordinates. Sampling, fill and decimation still use model dimensions. A nominal 474 mm stick at 10% is 47.4 mm before accounting for cuts and wear.

Small STL selects a 60,000-triangle target while keeping the sampling scale. This is about 3 MB for a binary STL. The file size is 84 bytes plus 50 bytes per triangle. The selected scale affects processing time, memory and fine detail. The target affects the final triangle count. Existing sessions keep their saved target until you select a new one.

The Seed slider (1 to 100) controls the centreline phases and frequency, branch attachment heights, angles and sizes, growth irregularity, fibre variation, warps, stock drift, defects and fault searches. Independent draws per branch keep existing attachments stable as you change the branch count. Manual cuts keep their chosen angle. Their small deviations follow the seed.

Core ring density varies only the soft gaps. Hard width stays fixed in millimetres. The soft gap at the end of each hard band starts at Outer soft gap divided by the square of Core ring density. Up to 20 mm diameter, the minimum gap stays constant through 28% of the radius and opens smoothly to the full outer gap by 94%. Above 20 mm, both distances grow with the square root of the diameter ratio. At 40 mm diameter the minimum-gap region extends to 3.96 mm from the pith, with full spacing by 13.29 mm. With the defaults the hard bands are 1.6 mm wide, separated by 0.016 mm in the core and 0.4 mm near the rim. Very narrow soft gaps blend into the hard material. Ring resistance defaults to 0.70.

Branches reports the attachment heights in millimetres from the base. Each branch searches the usable stem length and full circumference. Azimuth rotates the layout. The placement search favours separated roots, with headroom for the angled stubs.

Choose 1x, 3x, 5x, 10x, 15x or 20x. The grid has 72 times the selected scale across each horizontal axis and 160 times the scale along Z, plus 1.6 extra axial intervals per mm beyond 100 mm. Fine hull increases XY only. Plank exports crop unused XY margins on the same sampling lattice. At 5x and higher, the export worker resamples the wear field at finer physical spacing in overlapping Z bands. Cubic reconstruction smooths transitions across the wear voxels. Point and saw planes are evaluated separately. Higher sampling costs time and memory even when the final triangle target stays fixed. The panel estimates triangle count from the live mesh orientations, file size from the 50-byte STL records, and time from the preview sampling time plus estimated per-voxel processing costs. RAM is an approximate working budget. Actual runtime, peak memory and file size depend on hardware, shape and fill.

Target triangles defaults to 250,000. Move the slider fully left for the original mesh, or select a target from 10,000 to 2 million. Simplification runs only on export, after optional filling and extraction. It welds identical vertices across batches, weights plane error by area and local variation in normals, and fits a new position to the incident planes. A bounded two-pass smoothing step reduces residual faceting on smooth patches and protects sharp seams. Set the triangle target to zero to bypass both simplification and mesh smoothing. It checks neighbouring connectivity and rejects triangles that would flip or turn more than 60 degrees in a step. The final count can exceed the target if no safe collapses remain. A target above the original count leaves the mesh at its original resolution.

The progress bar shows the current stage and approximate work completed. During simplification it tracks triangles removed relative to the requested reduction. Time and memory are estimates. Thin features may lose detail, so inspect the exported mesh before printing. Build check-stl.exe using check-stl.cmd and pass it a filename to check edge counts, winding and signed volume.

Save binary STL writes coordinates in millimetres. STL does not store units. The export worker takes a snapshot, so edits affect only subsequent exports. Progress and cancellation are available in Model and export. Cancellation is checked between stages and batches. The temporary file is moved into place only on success. Unfilled exports stream groups of slices with a three-plane overlap. Decimation stores the indexed surface in memory. Large filled exports use overlapping bands with shared crossing planes to bound memory. The local flood fill can treat long enclosed cavities crossing a band boundary as open. Decimation still holds the whole indexed surface in memory.

## Batch STL export

Model and export opens a window with a preview of the current model, the seed range and mesh settings. Choose 1 file for a single seed or increase Seed count for a batch. Select a folder and press Start export. The progress bar covers the entire queue and shows the active seed and stage. The dialog starts at the current main seed and proposes up to five consecutive files. Enter a first seed and a count within 1 to 100 and select an existing folder. The dialog previews filenames and estimates combined time and disk size from the current model. RAM is an estimate for a single worker.

Each file uses the original model and export settings with a different main seed. The main seed varies both chop patterns, the point, miscuts and side cuts. Each local seed varies its own operation with the main seed held fixed. Older sessions keep their parameters and generate new cut patterns. For example, starting at 9 with three files and 5x sampling produces Lignin-009-5x.stl through Lignin-011-5x.stl. The batch runs one file at a time. The same settings apply to every file in the queue. A conflict with an existing filename prevents the batch from starting. A failure during export stops the queue at that seed. Cancel batch keeps completed STL files.

For approximately 3 MB per stick, select Small STL before opening Batch STL. The default saved target of 250,000 triangles can produce about 12.5 MB per file.

## Export fill radius

Fill is disabled by default and never runs in the live preview. Increase this radius only when you want to close the deepest parts of narrow cracks during export.

The post-process computes the Euclidean clearance of air voxels in millimetres, then flood fills ball centres reachable from the outside with six-way connectivity. A second distance transform finds voids beyond their reach. An allowance of one grid step or 0.34 mm, whichever is greater, preserves shallow impressions. This can bridge intentional splits. It cannot guarantee printable thickness, watertightness or support-free geometry. 

## Pits and splits

Choose Manual to set the starting angle, count and tip radius at the selected end before peeling. Tip radius is a percentage from pith to rim. Propagation controls axial reach and can drive the cut through the diameter at high settings. Select Faults to restore the strain-based searches.

The viewer opens on the top end with two automatic fault searches, 22 passes and fill disabled. Use --grain for the unfilled preset with no splits. Use Home to see the full stick. Use --split for the fault preset. The Split button in the top toolbar compares before and after. The Split on switch in Pits and splits changes the geometry.

Each fault search tests 64 seeded candidates. The first targets the selected end, the second the side, the third the opposite end and the fourth another side region. Angle bias centres each angular search. Change Seed under Erosion and Weak spots to move the candidates. Strain is a dimensionless loading control. Each candidate compares restrained shrinkage against local toughness using ring resistance, fibre density, mismatch over five points along the grain and edge exposure. The strongest candidate in each search opens only above its threshold. This approximates fracture initiation without solving elasticity or moving the surrounding material.

Propagation grows a wedge inward and along the fibres in both directions from the fault. The first search can split the whole model. Try one search, 100% propagation and a 2.8 mm rim opening with the default seed and Fine hull. Narrow gaps can bridge on the sampled grid.

Peel passes runs 0 to 120 iterations on the flat or chopped stock. The GPU builds a 3D signed field containing the branches, stub cuts and cracks, with a susceptibility value for each voxel. Each pass carries forward local damage. A receding weak neighbour reduces support for adjacent fibres and increases their susceptibility on the next pass. Each pass estimates the current surface crossing and tests 26 directions at three distances. The most obstructed sample on each ray determines visibility, so nearby walls shield the air beyond them. Open edges recede faster. Sheltering increases the protection of recesses. Zero retains the geometric visibility test. A flat face sees roughly half the sky. Decay there is concentrated in weak bundles and isolated defects. The same rule acts on every exposed surface present before any final pointing. Wood coordinates determine the material strength. Set passes to zero to isolate ring erosion.

Pit size variation changes the spread of weak pockets. Pit depth scales their susceptibility. Actual depth depends on exposure, fibre wear and the number of passes.

Run Lignin.exe --cuts or use Branches and Cut length to move all stub ends together. Short cuts rotate toward the local trunk tangent and leave a small lip. Longer cuts become perpendicular to the branch axis.

The --side preset compares the original side on the left with the worn side on the right. The model uses neutral grey shading. Select Shaded for the entire worn face. Use Hardness to find weaker material (dark) and Depth to show the calculated local recession in mm (dark means more). The split uses the same surface sample and lighting for both halves. Turn off Erosion and Weathering separately to isolate each effect.

Use the mouse wheel over either view to zoom toward the pointer, up to 12x. Drag the close-up to pan. Left-drag the hull to rotate it, right-drag to pan it. Home resets the 3D camera. Fit view resets close-up zoom and pan. The section probe uses left drag, with right drag for panning.

## Wear

Ring erosion sets the initial allowance on all exposed surfaces and ranges from 0 to 2 mm. Ring resistance protects the hard bands. Fibre wear scales the iterative weathering. Adjust Peel passes in Erosion or Pits and splits.

Select Erosion then Weak spots to adjust the material-space distribution of susceptible bundles. Spot spacing and length control the patch scale. Some sparse defects can pit even hard wood. The additional soft-wood groups occupy a single soft band between hard rings. They extend farther radially than tangentially and fade at the band edges. Each ring has a separate random pattern. Fibre contrast sets how strongly local fibre weakness affects the rate.

## Resolution and limitations

At 100 mm length Fine hull has 216 by 216 by 164 samples and Preview hull has 72 by 72 by 164. Interactive weathering uses about 0.234 mm voxels at the default dimensions. Export can refine this to about 0.088 mm at 20x. Extremely fine details still depend on the triangle target and simulation pitch. Close-ups project the surface along a viewing ray and can hide undercuts. Rotate the hull to inspect them. Local exposure approximates shelter and does not model water transport or distinguish a sealed cavity from an open one. Check exported meshes before printing.

Run Lignin.exe --test for field, visibility, mesh, seed, hardness and zoom checks. The occlusion.partial report compares one pass on a flat face, a rim and a sheltered groove of identical material. It also checks for localized pit loss on a hard face. Use --test-wear to compare a flat-ended copy of your session at 0, 14, 60 and 120 passes. The wear.partial report measures radius changes at grid resolution in the middle half of the stem. See export-panel.png, grain-hard.png, grain.png and deep.png for rendered examples.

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
