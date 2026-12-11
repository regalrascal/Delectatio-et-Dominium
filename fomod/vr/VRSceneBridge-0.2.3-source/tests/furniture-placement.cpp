#include "../src/FurniturePlacement.h"
#include <cassert>
#include <iostream>
#include <limits>
using namespace RE;
using bridge::FurniturePlacement;
void Near(const NiTransform& a,const NiTransform& b){
 assert((a.translate-b.translate).Length()<0.03F);
 assert(std::abs(a.scale-b.scale)<0.0001F);
 for(int i=0;i<3;++i)for(int j=0;j<3;++j)assert(std::abs(a.rotate.entry[i][j]-b.rotate.entry[i][j])<0.0001F);
}
int main(){
 NiTransform reference;reference.translate={25087.34F,-8279.18F,-3373.77F};
 reference.rotate.SetEulerAnglesXYZ(0,0,0.5235988F);
 NiTransform parent;parent.translate={1200,-3400,75};parent.rotate.SetEulerAnglesXYZ(0.13F,-0.2F,1.1F);parent.scale=1.7F;
 // Regression: a runtime cached root already carrying placement used to be
 // composed into reference again, producing an extra ~26,633 units of offset.
 NiTransform cachedRoot;cachedRoot.translate=reference.translate;
 auto oldWorld=reference*cachedRoot;
 assert((oldWorld.translate-reference.translate).Length()>26000);
 assert(std::abs(oldWorld.translate.z-2*reference.translate.z)<0.01F);
 FurniturePlacement placement;
 auto local=placement.Local(parent,reference);
 Near(parent*local,reference); // cachedRoot deliberately has no input path.
 assert(placement.Capture(reference,reference));
 Near(parent*placement.Local(parent,reference),reference);
 // Preserve a real model-root offset measured from original loaded 3D.
 placement.Reset();NiTransform offset;offset.translate={3,4,-8};offset.rotate.SetEulerAnglesXYZ(.1F,0,-.1F);offset.scale=.8F;
 const auto originalWorld=reference*offset;
 assert(placement.Capture(reference,originalWorld));
 Near(placement.Expected(reference),originalWorld);
 Near(parent*placement.Local(parent,reference),originalWorld);
 // The local must be recomputed against the final parent after attachment.
 auto movedParent=parent;movedParent.translate={-9000,6000,-125};movedParent.scale=.5F;
 Near(movedParent*placement.Local(movedParent,reference),originalWorld);
 // A same-target replacement can have no original 3D: identity offset is safe.
 placement.Reset();Near(movedParent*placement.Local(movedParent,reference),reference);
 assert(!placement.Capture(reference,oldWorld)); // Reject remote stale originals.
 assert(!placement.captured);Near(placement.Expected(reference),reference);
 auto invalid=parent;invalid.scale=0;assert(!FurniturePlacement::Valid(invalid));
 invalid=parent;invalid.translate.x=std::numeric_limits<float>::quiet_NaN();assert(!FurniturePlacement::Valid(invalid));
 invalid=parent;for(auto& row:invalid.rotate.entry)for(auto& v:row)v=0;assert(!FurniturePlacement::Valid(invalid));
 // Repeated placement does not accumulate reference translation.
 for(int i=0;i<10000;++i)Near(parent*placement.Local(parent,reference),reference);
 std::cout<<"PASS: actual CommonLib NiTransform; cached-root double-placement regression; real model offset; rotated/scaled/changed parent; invalid input; 10000-frame no accumulation\n";
}
