"""Deterministic A4:index4 palettes for the compiled color movie prototype.

The existing low-resolution PNG defines dimensions and coverage. The original
Studio WebP supplies RGB, downsampled in premultiplied space. No new bytes per
texel. Each palette is sixteen RGB565 entries, aligned to whole words.
"""
import cv2
import numpy as np
from pathlib import Path

def read_rgb(path, shape):
    if not path.exists(): return None
    a=cv2.imread(str(path),cv2.IMREAD_UNCHANGED)
    if a is None: return None
    if a.dtype!=np.uint8: a=(a>>8).astype(np.uint8)
    if a.ndim==2: a=cv2.cvtColor(a,cv2.COLOR_GRAY2BGR)
    h,w=shape
    if a.shape[:2] not in ((h,w),(h*8,w*8)): return None
    rgb=a[...,:3][...,::-1].astype(np.float32)
    if a.shape[:2]!=(h,w):
        cover=a[...,3].astype(np.float32)/255 if a.shape[2]==4 else np.ones(a.shape[:2],np.float32)
        mass=cv2.resize(cover,(w,h),interpolation=cv2.INTER_AREA)
        rgb=cv2.resize(rgb*cover[...,None],(w,h),interpolation=cv2.INTER_AREA)/np.maximum(mass[...,None],1e-6)
    return np.rint(rgb).clip(0,255).astype(np.uint8)

def rgb565(rgb):
    q=rgb.astype(np.uint32)
    return (((q[...,0]*31+127)//255)<<11|((q[...,1]*63+127)//255)<<5|((q[...,2]*31+127)//255)).astype(np.uint16)

def palette16(rgb, alpha, alternate=None):
    # Quantize to RGB565 before building a weighted histogram. Splitting by
    # weighted median is reproducible; no randomized OpenCV kmeans.
    codes=rgb565(rgb)
    flat=codes.ravel()
    hist=np.bincount(flat,weights=alpha.ravel(),minlength=65536)
    keys=np.flatnonzero(hist)
    if not len(keys): return np.zeros_like(alpha),[0]*16,[0]*16
    pts=np.stack([(keys>>11)*255/31,((keys>>5)&63)*255/63,(keys&31)*255/31],axis=1)
    weights=hist[keys]
    boxes=[np.arange(len(keys))]
    while len(boxes)<16:
        scores=[float(np.max(np.ptp(pts[b],axis=0))*weights[b].sum()) if len(b)>1 else -1 for b in boxes]
        i=int(np.argmax(scores))
        if scores[i]<0: break
        b=boxes.pop(i)
        axis=int(np.argmax(np.ptp(pts[b],axis=0)))
        b=b[np.argsort(pts[b,axis],kind='stable')]
        cut=min(len(b)-1,max(1,int(np.searchsorted(np.cumsum(weights[b]),weights[b].sum()/2))+1))
        boxes.extend((b[:cut],b[cut:]))
    centers=np.stack([np.average(pts[b],axis=0,weights=weights[b]) for b in boxes])
    # Round centers to actual stored colors, then choose closest stored color.
    pal=rgb565(np.rint(centers).astype(np.uint8)).astype(np.uint32)
    actual=np.stack([(pal>>11)*255/31,((pal>>5)&63)*255/63,(pal&31)*255/31],axis=1)
    nearest=np.argmin(((pts[:,None,:]-actual[None,:,:])**2).sum(axis=2),axis=1)
    lookup=np.zeros(65536,np.uint8);lookup[keys]=nearest
    index=lookup[codes]
    her=pal.copy()
    if alternate is not None:
        for i in range(len(pal)):
            m=(index==i)&(alpha!=0)
            if m.any(): her[i]=rgb565(np.rint(np.average(alternate[m],axis=0,weights=alpha[m])).astype(np.uint8))
    return index, [int(x) for x in pal]+[0]*(16-len(pal)), [int(x) for x in her]+[0]*(16-len(her))

def encode(name,here,v,k,report):
    alpha=np.rint(k*15).astype(np.uint8)
    if name in ('letters','frame-text'):
        # Existing dialogue threshold tests depend on the low nibble's luma.
        report.append({'name':name,'source':'legacy dialogue luma'})
        return (alpha<<4)|np.rint(v*15).astype(np.uint8),None,None
    full=Path(here).parent/'studio'/'full'
    rgb=read_rgb(full/(name+'.webp'),v.shape)
    source='studio/full'
    if rgb is None:
        rgb=read_rgb(Path(here)/'art'/(name+'.png'),v.shape)
        source='small PNG fallback'
    if rgb is None:
        rgb=np.repeat(np.rint(v*255).astype(np.uint8)[...,None],3,axis=2)
        source='luma fallback'
    alt=read_rgb(full/('her-'+name+'.webp'),v.shape)
    index,pal,her=palette16(rgb,alpha,alt)
    report.append({'name':name,'source':source,'palette_colors':len(set(pal)),
                   'alternate':alt is not None,'texels':int(alpha.size)})
    return (alpha<<4)|index,pal,her if alt is not None else None
