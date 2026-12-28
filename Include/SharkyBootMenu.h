// SPDX-License-Identifier: MIT
// SharkyBootMenu.h — Portable, zero-float, zero-heap full-screen 32-bit GOP
// framebuffer renderer for WinSheng (Xiaomi Pad 6S Pro / SM8550, 3048x2032 native).
//
// Features:
//   - Solid matte dark obsidian aesthetic (#0B0D12), ZERO gradients anywhere.
//   - Analytical Q24.8 fixed-point Signed Distance Field (SDF) rounded cards
//     with razor-crisp subpixel anti-aliased borders and left accent pill.
//   - Retina 8-bit anti-aliased Inter Display typography (SharkyBootMenuFont.h):
//       * Pre-kerned Inter SemiBold title ("Sharky Boot Menu")
//       * Full printable ASCII (0x20..0x7E) Inter Medium atlas + 654 FreeType
//         kerning pairs for rendering ANY dynamically discovered OS label with
//         exact optical cap-height centering and automatic "..." truncation.
//   - Exact 1:1 native fast path at 3048x2032 / 2032x3048 and 2D bilinear
//     scaling for any arbitrary resolution / aspect ratio.
//   - Supports 1..6 dynamic OS cards plus optional 3px bottom accent hairline
//     during the auto-boot countdown (vanishing immediately on keypress).
//   - Full-screen pure-black framebuffer clear (0x00000000) across entire Stride*Height.
#ifndef SHARKY_BOOT_MENU_H
#define SHARKY_BOOT_MENU_H

#include "SharkyBootMenuFont.h"
#include "SharkyBootMenuSugar.h"

#define SHARKY_MENU_ITEM_COUNT  2u  /* Legacy default count */
#define SHARKY_MENU_MAX_ITEMS   6u  /* Dynamic multi-OS capacity (1..6 cards) */
#define SHARKY_MENU_LABEL_MAX   48u /* Null-terminated ASCII display label buffer */
#define SHARKY_MENU_REF_HEIGHT  2032u

/* Aurora Night / Sugar theme palette (0x00RRGGBB).  Deep violet night sky,
 * translucent lavender glass cards with a soft glow, and hand-drawn OS tiles. */
#define SHARKY_COL_CANVAS       0x0C0A18u
#define SHARKY_COL_TITLE        0xF6F3FFu
#define SHARKY_COL_SUBTITLE     0xD0CBE6u
#define SHARKY_COL_EYEBROW      0x8E8CB8u
#define SHARKY_COL_CARD_SEL_BG  0x6A60A8u
#define SHARKY_COL_CARD_SEL_BG2 0x302A5Cu
#define SHARKY_COL_CARD_SEL_BD  0xE4E0FFu
#define SHARKY_COL_CARD_SEL_BD2 0xB0A4FFu
#define SHARKY_COL_CARD_SEL_TX  0xFFFFFFu
#define SHARKY_COL_CARD_SEL_GLOW 0x8C82FFu
#define SHARKY_COL_CARD_UNS_BG  0x282442u
#define SHARKY_COL_CARD_UNS_BG2 0x1E1B33u
#define SHARKY_COL_CARD_UNS_BD  0x686292u
#define SHARKY_COL_CARD_UNS_TX  0xA7A1C4u
#define SHARKY_COL_SUB_SEL      0xD4CFECu
#define SHARKY_COL_SUB_UNS      0x928CACu
#define SHARKY_COL_ACCENT       0x8A86FFu
#define SHARKY_CARD_SEL_ALPHA   245u
#define SHARKY_CARD_UNS_ALPHA   225u


typedef enum {
  SharkyPixelBgrx = 0, /* EFI PixelBlueGreenRedReserved8BitPerColor: LE 0x00RRGGBB */
  SharkyPixelRgbx = 1  /* EFI PixelRedGreenBlueReserved8BitPerColor: LE 0x00BBGGRR */
} SHARKY_PIXEL_FORMAT;

typedef struct {
  sharky_u32         *Pixels;
  sharky_u32          Width;
  sharky_u32          Height;
  sharky_u32          Stride; /* PixelsPerScanLine (>= Width) */
  SHARKY_PIXEL_FORMAT Format;
} SHARKY_FB;

typedef struct {
  sharky_i32 X;
  sharky_i32 Y;
  sharky_i32 W;
  sharky_i32 H;
} SHARKY_RECT;

typedef struct {
  sharky_u32  ScaleNum;
  sharky_u32  ScaleDen;
  sharky_u32  ItemCount;
  char        Labels[SHARKY_MENU_MAX_ITEMS][SHARKY_MENU_LABEL_MAX];
  SHARKY_RECT TitleRect;
  SHARKY_RECT CardRect[SHARKY_MENU_MAX_ITEMS];
  SHARKY_RECT CardsBounds;
  sharky_i32  CardRadius256;
  sharky_i32  BorderWidth256;
  sharky_i32  PillInsetX;
  sharky_i32  PillWidth;
  sharky_i32  PillHeight;
  sharky_i32  TextInsetX;
  sharky_i32  TextRightPad;
  sharky_i32  HairlineHeight;
  sharky_i32  GlowMargin;
  sharky_i32  LeftX;   /* design-space origin X (centres the 3048x2032 frame) */
  sharky_i32  TopY;    /* design-space origin Y */
} SHARKY_MENU_LAYOUT;

/* Index of the entry that carries the small "默认" (default) chip. */
static sharky_u32 gSharkyMenuDefaultIndex = 0u;

static inline void
SharkyCopyLabel (char *Dst, sharky_u32 DstCap, const char *Src)
{
  if (Dst == NULL || DstCap == 0u) {
    return;
  }
  sharky_u32 i = 0u;
  if (Src != NULL) {
    while (Src[i] != '\0' && i + 1u < DstCap) {
      sharky_u8 Ch = (sharky_u8)Src[i];
      Dst[i] = (Ch >= SHARKY_FONT_ASCII_FIRST && Ch <= SHARKY_FONT_ASCII_LAST) ? (char)Ch : ' ';
      i++;
    }
  }
  Dst[i] = '\0';
}

static inline sharky_u32
SharkyPackRgb (SHARKY_PIXEL_FORMAT Fmt, sharky_u8 R, sharky_u8 G, sharky_u8 B)
{
  if (Fmt == SharkyPixelRgbx) {
    return ((sharky_u32)B << 16) | ((sharky_u32)G << 8) | (sharky_u32)R;
  }
  return ((sharky_u32)R << 16) | ((sharky_u32)G << 8) | (sharky_u32)B;
}

static inline sharky_u32
SharkyPackHex (SHARKY_PIXEL_FORMAT Fmt, sharky_u32 RgbHex)
{
  sharky_u8 R = (sharky_u8)((RgbHex >> 16) & 0xFFu);
  sharky_u8 G = (sharky_u8)((RgbHex >> 8) & 0xFFu);
  sharky_u8 B = (sharky_u8)(RgbHex & 0xFFu);
  return SharkyPackRgb (Fmt, R, G, B);
}

static inline void
SharkyUnpackPixel (SHARKY_PIXEL_FORMAT Fmt, sharky_u32 Px, sharky_u8 *R, sharky_u8 *G, sharky_u8 *B)
{
  if (Fmt == SharkyPixelRgbx) {
    *R = (sharky_u8)(Px & 0xFFu);
    *G = (sharky_u8)((Px >> 8) & 0xFFu);
    *B = (sharky_u8)((Px >> 16) & 0xFFu);
  } else {
    *R = (sharky_u8)((Px >> 16) & 0xFFu);
    *G = (sharky_u8)((Px >> 8) & 0xFFu);
    *B = (sharky_u8)(Px & 0xFFu);
  }
}

static inline sharky_u32
SharkyBlendRgb (SHARKY_PIXEL_FORMAT Fmt, sharky_u32 BgPx, sharky_u32 FgHex, sharky_u32 Alpha255)
{
  if (Alpha255 == 0u) {
    return BgPx;
  }
  if (Alpha255 >= 255u) {
    return SharkyPackHex (Fmt, FgHex);
  }
  sharky_u8 Br, Bg, Bb;
  SharkyUnpackPixel (Fmt, BgPx, &Br, &Bg, &Bb);
  sharky_u32 Fr = (FgHex >> 16) & 0xFFu;
  sharky_u32 Fg = (FgHex >> 8) & 0xFFu;
  sharky_u32 Fb = FgHex & 0xFFu;
  sharky_u32 Inv = 255u - Alpha255;
  sharky_u8 Or = (sharky_u8)((Fr * Alpha255 + (sharky_u32)Br * Inv + 127u) / 255u);
  sharky_u8 Og = (sharky_u8)((Fg * Alpha255 + (sharky_u32)Bg * Inv + 127u) / 255u);
  sharky_u8 Ob = (sharky_u8)((Fb * Alpha255 + (sharky_u32)Bb * Inv + 127u) / 255u);
  return SharkyPackRgb (Fmt, Or, Og, Ob);
}

/* ---- Aurora Glass helpers ------------------------------------------------ */

/* Linear interpolation between two 0xRRGGBB colours (T256 0..255). */
static inline sharky_u32
SharkyMixHex (sharky_u32 HexA, sharky_u32 HexB, sharky_u32 T256)
{
  if (T256 == 0u) { return HexA; }
  if (T256 >= 255u) { return HexB; }
  sharky_u32 Inv = 255u - T256;
  sharky_u32 Ar = (HexA >> 16) & 0xFFu, Ag = (HexA >> 8) & 0xFFu, Ab = HexA & 0xFFu;
  sharky_u32 Br = (HexB >> 16) & 0xFFu, Bg = (HexB >> 8) & 0xFFu, Bb = HexB & 0xFFu;
  sharky_u32 R = (Ar * Inv + Br * T256 + 127u) / 255u;
  sharky_u32 G = (Ag * Inv + Bg * T256 + 127u) / 255u;
  sharky_u32 B = (Ab * Inv + Bb * T256 + 127u) / 255u;
  return (R << 16) | (G << 8) | B;
}

/* Per-channel linear interpolation of two packed pixels (T255 0..255). */
static inline sharky_u32
SharkyMixPx (SHARKY_PIXEL_FORMAT Fmt, sharky_u32 PxA, sharky_u32 PxB, sharky_u32 T255)
{
  if (T255 == 0u) { return PxA; }
  if (T255 >= 255u) { return PxB; }
  sharky_u8 Ar, Ag, Ab, Br, Bg, Bb;
  SharkyUnpackPixel (Fmt, PxA, &Ar, &Ag, &Ab);
  SharkyUnpackPixel (Fmt, PxB, &Br, &Bg, &Bb);
  sharky_u32 Inv = 255u - T255;
  sharky_u8 R = (sharky_u8)(((sharky_u32)Ar * Inv + (sharky_u32)Br * T255 + 127u) / 255u);
  sharky_u8 G = (sharky_u8)(((sharky_u32)Ag * Inv + (sharky_u32)Bg * T255 + 127u) / 255u);
  sharky_u8 B = (sharky_u8)(((sharky_u32)Ab * Inv + (sharky_u32)Bb * T255 + 127u) / 255u);
  return SharkyPackRgb (Fmt, R, G, B);
}

static inline sharky_u64 SharkyISqrt64 (sharky_u64 N);

/* Soft radial colour field used by the Aurora Night backdrop.  f = (1-d/r)^2 * s,
 * evaluated in integers (no floating point). */
static inline sharky_u32
SharkySugarGlowHex (
  sharky_u32 Base,
  sharky_i32 X, sharky_i32 Y,
  sharky_i32 Cx, sharky_i32 Cy,
  sharky_i32 Radius,
  sharky_u32 GlowHex,
  sharky_u32 Strength255
  )
{
  sharky_i64 Dx = (sharky_i64)X - Cx;
  sharky_i64 Dy = (sharky_i64)Y - Cy;
  sharky_u64 D2 = (sharky_u64)(Dx * Dx + Dy * Dy);
  sharky_u64 R2 = (sharky_u64)Radius * (sharky_u64)Radius;
  if (D2 >= R2) { return Base; }
  sharky_u64 D  = SharkyISqrt64 (D2);
  sharky_u64 Dw = (((sharky_u64)Radius - D) * 256u) / (sharky_u64)Radius;
  sharky_u32 F  = (sharky_u32)((Dw * Dw * Strength255) >> 16);
  return SharkyMixHex (Base, GlowHex, F);
}

/* Aurora Night backdrop: vertical violet-night gradient, three soft radial
 * light fields and a gentle elliptical vignette.  Pure function of (X,Y,W,H). */
static inline sharky_u32
SharkyBackdropRgb (sharky_u32 X, sharky_u32 Y, sharky_u32 W, sharky_u32 H)
{
  if (W == 0u) { W = 1u; }
  if (H == 0u) { H = 1u; }
  sharky_u32 T = (sharky_u32)(((sharky_u64)Y * 510u) / (sharky_u64)H);
  if (T > 510u) { T = 510u; }
  sharky_u32 C;
  if (T <= 255u) {
    C = SharkyMixHex (0x1C1834u, 0x16122Au, T);
  } else {
    sharky_u32 T2 = T - 255u;
    if (T2 > 255u) { T2 = 255u; }
    C = SharkyMixHex (0x16122Au, 0x0C0A18u, T2);
  }

  sharky_i32 Dx = (sharky_i32)(((sharky_u64)X * 3048u) / (sharky_u64)W);
  sharky_i32 Dy = (sharky_i32)(((sharky_u64)Y * 2032u) / (sharky_u64)H);
  C = SharkySugarGlowHex (C, Dx, Dy,  330,  -120, 1400, 0x4E3C8Cu, 191u);
  C = SharkySugarGlowHex (C, Dx, Dy, 2480,   560, 1250, 0x5646A0u, 140u);
  C = SharkySugarGlowHex (C, Dx, Dy, 1250,  2050, 1500, 0x1E183Cu, 128u);

  {
    sharky_i32 Vx = Dx - 1500; if (Vx < 0) { Vx = -Vx; }
    sharky_i32 Vy = Dy - 1050; if (Vy < 0) { Vy = -Vy; }
    sharky_u64 U  = ((sharky_u64)Vx * 256u) / 1900u;
    sharky_u64 V  = ((sharky_u64)Vy * 256u) / 1300u;
    sharky_u64 Rr = SharkyISqrt64 (U * U + V * V);
    if (Rr > 141u) {
      sharky_u64 Rv = ((Rr - 141u) * 256u) / 205u;
      if (Rv > 256u) { Rv = 256u; }
      sharky_u32 Dark = (sharky_u32)((Rv * 141u) >> 8);
      C = SharkyMixHex (C, 0x000000u, Dark);
    }
  }
  return C;
}

static inline sharky_u32
SharkyBackdropPx (const SHARKY_FB *Fb, sharky_i32 X, sharky_i32 Y)
{
  return SharkyPackHex (Fb->Format, SharkyBackdropRgb ((sharky_u32)X, (sharky_u32)Y, Fb->Width, Fb->Height));
}

static inline void
SharkyFillBackdrop (const SHARKY_FB *Fb)
{
  for (sharky_i32 Py = 0; Py < (sharky_i32)Fb->Height; Py++) {
    sharky_u32 *Row = Fb->Pixels + (sharky_usize)Py * (sharky_usize)Fb->Stride;
    for (sharky_i32 Px = 0; Px < (sharky_i32)Fb->Width; Px++) {
      Row[Px] = SharkyBackdropPx (Fb, Px, Py);
    }
  }
}

/* Exact integer floor square root for 64-bit unsigned values (zero float deps). */
static inline sharky_u64
SharkyISqrt64 (sharky_u64 N)
{
  sharky_u64 Res = 0u;
  sharky_u64 Bit = 1ULL << 62;
  while (Bit > N) {
    Bit >>= 2;
  }
  while (Bit != 0u) {
    if (N >= Res + Bit) {
      N -= Res + Bit;
      Res = (Res >> 1) + Bit;
    } else {
      Res >>= 1;
    }
    Bit >>= 2;
  }
  return Res;
}

static inline sharky_i32
SharkyScaleI32 (sharky_i32 Val, sharky_u32 Num, sharky_u32 Den)
{
  if (Num == Den) {
    return Val;
  }
  sharky_i64 Prod = (sharky_i64)Val * (sharky_i64)Num;
  if (Prod >= 0) {
    return (sharky_i32)((Prod + (sharky_i64)(Den / 2u)) / (sharky_i64)Den);
  }
  return (sharky_i32)((Prod - (sharky_i64)(Den / 2u)) / (sharky_i64)Den);
}

static inline sharky_i32
SharkyClampCov255 (sharky_i64 Dist256)
{
  /* Smooth 1-pixel anti-aliasing ramp over [-128, +128] in Q24.8 subpixel units. */
  sharky_i64 Cov = 128 - Dist256;
  if (Cov <= 0) {
    return 0;
  }
  if (Cov >= 256) {
    return 255;
  }
  return (sharky_i32)((Cov * 255 + 128) >> 8);
}

/* Exact analytical rounded-rectangle signed distance at pixel center (Px, Py),
 * returned in Q24.8 units (256 = 1.0 pixel; negative inside, positive outside). */
static inline sharky_i64
SharkyRoundedRectSdf256 (
  sharky_i32 Px,
  sharky_i32 Py,
  sharky_i64 Cx256,
  sharky_i64 Cy256,
  sharky_i64 Hx256,
  sharky_i64 Hy256,
  sharky_i64 R256
  )
{
  sharky_i64 X256 = ((sharky_i64)Px << 8) + 128;
  sharky_i64 Y256 = ((sharky_i64)Py << 8) + 128;
  sharky_i64 Dx = X256 - Cx256;
  sharky_i64 Dy = Y256 - Cy256;
  if (Dx < 0) { Dx = -Dx; }
  if (Dy < 0) { Dy = -Dy; }

  sharky_i64 Qx = Dx - (Hx256 - R256);
  sharky_i64 Qy = Dy - (Hy256 - R256);
  if (Qx > 0 && Qy > 0) {
    sharky_u64 Sq = (sharky_u64)Qx * (sharky_u64)Qx + (sharky_u64)Qy * (sharky_u64)Qy;
    return (sharky_i64)SharkyISqrt64 (Sq) - R256;
  }
  return ((Qx > Qy) ? Qx : Qy) - R256;
}

static inline void
SharkyComputeLayoutDynamic (
  sharky_u32        Width,
  sharky_u32        Height,
  sharky_u32        ItemCount,
  const char *const *Labels,
  SHARKY_MENU_LAYOUT *Out
  )
{
  if (ItemCount == 0u) {
    ItemCount = 1u;
  }
  if (ItemCount > SHARKY_MENU_MAX_ITEMS) {
    ItemCount = SHARKY_MENU_MAX_ITEMS;
  }
  Out->ItemCount = ItemCount;
  for (sharky_u32 i = 0u; i < SHARKY_MENU_MAX_ITEMS; i++) {
    if (Labels != NULL && i < ItemCount && Labels[i] != NULL && Labels[i][0] != '\0') {
      SharkyCopyLabel (Out->Labels[i], SHARKY_MENU_LABEL_MAX, Labels[i]);
    } else {
      Out->Labels[i][0] = '\0';
    }
    Out->CardRect[i].X = 0;
    Out->CardRect[i].Y = 0;
    Out->CardRect[i].W = 0;
    Out->CardRect[i].H = 0;
  }

  /* Fixed 3048x2032 design space, uniformly scaled and centred.  The layout no
   * longer changes with ItemCount: cards always start at the same place. */
  sharky_u32 MinDim = (Width < Height) ? Width : Height;
  sharky_u64 WidthFit = ((sharky_u64)Width * SHARKY_MENU_REF_HEIGHT) / 3048u;
  sharky_u32 ScaleNum = MinDim;
  if (WidthFit < (sharky_u64)ScaleNum) {
    ScaleNum = (sharky_u32)WidthFit;
  }
  if (ScaleNum < 256u) {
    ScaleNum = 256u;
  }
  sharky_u32 ScaleDen = SHARKY_MENU_REF_HEIGHT;
  Out->ScaleNum = ScaleNum;
  Out->ScaleDen = ScaleDen;

  sharky_i32 FrameW = SharkyScaleI32 (3048, ScaleNum, ScaleDen);
  sharky_i32 FrameH = SharkyScaleI32 (2032, ScaleNum, ScaleDen);
  sharky_i32 LeftX  = ((sharky_i32)Width  - FrameW) / 2;
  sharky_i32 TopY   = ((sharky_i32)Height - FrameH) / 2;
  if (LeftX < 0) { LeftX = 0; }
  if (TopY  < 0) { TopY  = 0; }
  Out->LeftX = LeftX;
  Out->TopY  = TopY;

  Out->TitleRect.X = LeftX + SharkyScaleI32 (677, ScaleNum, ScaleDen);
  Out->TitleRect.Y = TopY  + SharkyScaleI32 (202, ScaleNum, ScaleDen);
  Out->TitleRect.W = SharkyScaleI32 (726, ScaleNum, ScaleDen);
  Out->TitleRect.H = SharkyScaleI32 (117, ScaleNum, ScaleDen);

  for (sharky_u32 i = 0u; i < ItemCount; i++) {
    Out->CardRect[i].X = LeftX + SharkyScaleI32 (540, ScaleNum, ScaleDen);
    Out->CardRect[i].Y = TopY  + SharkyScaleI32 (560 + (sharky_i32)i * 232, ScaleNum, ScaleDen);
    Out->CardRect[i].W = SharkyScaleI32 (1000, ScaleNum, ScaleDen);
    Out->CardRect[i].H = SharkyScaleI32 (206,  ScaleNum, ScaleDen);
  }

  Out->GlowMargin = SharkyScaleI32 (13, ScaleNum, ScaleDen);
  if (Out->GlowMargin < 2) { Out->GlowMargin = 2; }

  Out->CardsBounds.X = Out->CardRect[0].X - Out->GlowMargin;
  Out->CardsBounds.Y = Out->CardRect[0].Y - Out->GlowMargin;
  Out->CardsBounds.W = Out->CardRect[0].W + 2 * Out->GlowMargin;
  Out->CardsBounds.H = (Out->CardRect[ItemCount - 1u].Y + Out->CardRect[ItemCount - 1u].H)
                     - Out->CardRect[0].Y + 2 * Out->GlowMargin;

  Out->CardRadius256  = SharkyScaleI32 (40 * 256, ScaleNum, ScaleDen);
  Out->BorderWidth256 = SharkyScaleI32 (4 * 256,  ScaleNum, ScaleDen);
  if (Out->BorderWidth256 < 256) { Out->BorderWidth256 = 256; }
  Out->PillInsetX     = SharkyScaleI32 (30, ScaleNum, ScaleDen);
  Out->PillWidth      = SharkyScaleI32 (7,  ScaleNum, ScaleDen);
  Out->PillHeight     = SharkyScaleI32 (56, ScaleNum, ScaleDen);
  Out->TextInsetX     = SharkyScaleI32 (192, ScaleNum, ScaleDen);
  Out->TextRightPad   = SharkyScaleI32 (44,  ScaleNum, ScaleDen);
  Out->HairlineHeight = SharkyScaleI32 (3,   ScaleNum, ScaleDen);
  if (Out->HairlineHeight < 2) { Out->HairlineHeight = 2; }
}

static inline void
SharkyComputeLayout (sharky_u32 Width, sharky_u32 Height, SHARKY_MENU_LAYOUT *Out)
{
  static const char *const DefaultLabels[2] = { "Windows", "HyperOS" };
  SharkyComputeLayoutDynamic (Width, Height, 2u, DefaultLabels, Out);
}

/* Fill a clipped rectangle with a solid color. */
static inline void
SharkyFillRectSolid (const SHARKY_FB *Fb, sharky_i32 X, sharky_i32 Y, sharky_i32 W, sharky_i32 H, sharky_u32 RgbHex)
{
  if (Fb == NULL || Fb->Pixels == NULL || W <= 0 || H <= 0) {
    return;
  }
  sharky_i32 X0 = (X < 0) ? 0 : X;
  sharky_i32 Y0 = (Y < 0) ? 0 : Y;
  sharky_i32 X1 = X + W;
  sharky_i32 Y1 = Y + H;
  if (X1 > (sharky_i32)Fb->Width)  { X1 = (sharky_i32)Fb->Width; }
  if (Y1 > (sharky_i32)Fb->Height) { Y1 = (sharky_i32)Fb->Height; }
  if (X0 >= X1 || Y0 >= Y1) {
    return;
  }
  sharky_u32 Px = SharkyPackHex (Fb->Format, RgbHex);
  for (sharky_i32 Py = Y0; Py < Y1; Py++) {
    sharky_u32 *Row = Fb->Pixels + (sharky_usize)Py * (sharky_usize)Fb->Stride;
    for (sharky_i32 P = X0; P < X1; P++) {
      Row[P] = Px;
    }
  }
}

/* Decode a single scanline of a PackBits RLE stream into OutRow[0..Width-1]. */
static inline void
SharkyDecodeRleStream (
  const sharky_u8 *Data,
  sharky_u32       DataSize,
  sharky_u32       RowOffset,
  sharky_u32       Width,
  sharky_u8       *OutRow
  )
{
  for (sharky_u32 i = 0u; i < Width; i++) {
    OutRow[i] = 0u;
  }
  sharky_u32 Pos = RowOffset;
  sharky_u32 X = 0u;
  while (X < Width && Pos < DataSize) {
    sharky_u8 Ctrl = Data[Pos++];
    if ((Ctrl & 0x80u) != 0u) {
      sharky_u32 Cnt = (sharky_u32)(Ctrl & 0x7Fu) + 1u;
      if (Pos >= DataSize) {
        break;
      }
      sharky_u8 Val = Data[Pos++];
      if (X + Cnt > Width) {
        Cnt = Width - X;
      }
      for (sharky_u32 k = 0u; k < Cnt; k++) {
        OutRow[X++] = Val;
      }
    } else {
      sharky_u32 Cnt = (sharky_u32)Ctrl + 1u;
      if (Pos + Cnt > DataSize) {
        Cnt = DataSize - Pos;
      }
      if (X + Cnt > Width) {
        Cnt = Width - X;
      }
      for (sharky_u32 k = 0u; k < Cnt; k++) {
        OutRow[X++] = Data[Pos++];
      }
    }
  }
}

static inline void
SharkyDecodeRleRow (const SHARKY_GLYPH_RUN *Glyph, sharky_u32 RowIdx, sharky_u8 *OutRow)
{
  if (RowIdx >= Glyph->Height) {
    for (sharky_u32 i = 0u; i < Glyph->Width; i++) { OutRow[i] = 0u; }
    return;
  }
  SharkyDecodeRleStream (Glyph->Data, Glyph->DataSize, Glyph->RowOffsets[RowIdx], Glyph->Width, OutRow);
}

/* Composite an anti-aliased glyph run onto the framebuffer (used for pre-kerned title). */
static inline void
SharkyDrawGlyphRun (
  const SHARKY_FB        *Fb,
  const SHARKY_GLYPH_RUN *Glyph,
  sharky_i32              DstX,
  sharky_i32              DstY,
  sharky_u32              ScaleNum,
  sharky_u32              ScaleDen,
  sharky_u32              FgHex
  )
{
  if (Fb == NULL || Fb->Pixels == NULL || Glyph == NULL || Glyph->Width == 0u || Glyph->Height == 0u) {
    return;
  }
  if (Glyph->Width > SHARKY_FONT_MAX_RUN_WIDTH) {
    return;
  }

  /* Fast 1:1 native path (exact zero-blur rasterized Inter Display at 3048x2032 / 2032x3048) */
  if (ScaleNum == ScaleDen) {
    sharky_u8 RowBuf[SHARKY_FONT_MAX_RUN_WIDTH];
    sharky_i32 Sw = (sharky_i32)Glyph->Width;
    sharky_i32 Sh = (sharky_i32)Glyph->Height;
    sharky_i32 Y0 = (DstY < 0) ? -DstY : 0;
    sharky_i32 Y1 = Sh;
    if (DstY + Y1 > (sharky_i32)Fb->Height) { Y1 = (sharky_i32)Fb->Height - DstY; }
    sharky_i32 X0 = (DstX < 0) ? -DstX : 0;
    sharky_i32 X1 = Sw;
    if (DstX + X1 > (sharky_i32)Fb->Width) { X1 = (sharky_i32)Fb->Width - DstX; }
    if (X0 >= X1 || Y0 >= Y1) {
      return;
    }

    for (sharky_i32 Sy = Y0; Sy < Y1; Sy++) {
      SharkyDecodeRleRow (Glyph, (sharky_u32)Sy, RowBuf);
      sharky_u32 *DstRow = Fb->Pixels + (sharky_usize)(DstY + Sy) * (sharky_usize)Fb->Stride + DstX;
      for (sharky_i32 Sx = X0; Sx < X1; Sx++) {
        sharky_u8 A = RowBuf[Sx];
        if (A != 0u) {
          DstRow[Sx] = SharkyBlendRgb (Fb->Format, DstRow[Sx], FgHex, (sharky_u32)A);
        }
      }
    }
    return;
  }

  /* Scaled bilinear path for arbitrary resolutions (e.g. 1920x1080, 1280x720) */
  sharky_i32 DstW = SharkyScaleI32 ((sharky_i32)Glyph->Width,  ScaleNum, ScaleDen);
  sharky_i32 DstH = SharkyScaleI32 ((sharky_i32)Glyph->Height, ScaleNum, ScaleDen);
  if (DstW <= 0 || DstH <= 0) {
    return;
  }
  sharky_u8 Row0[SHARKY_FONT_MAX_RUN_WIDTH];
  sharky_u8 Row1[SHARKY_FONT_MAX_RUN_WIDTH];
  sharky_u32 Cached0 = 0xFFFFFFFFu;
  sharky_u32 Cached1 = 0xFFFFFFFFu;

  sharky_i32 Dy0 = (DstY < 0) ? -DstY : 0;
  sharky_i32 Dy1 = DstH;
  if (DstY + Dy1 > (sharky_i32)Fb->Height) { Dy1 = (sharky_i32)Fb->Height - DstY; }
  sharky_i32 Dx0 = (DstX < 0) ? -DstX : 0;
  sharky_i32 Dx1 = DstW;
  if (DstX + Dx1 > (sharky_i32)Fb->Width) { Dx1 = (sharky_i32)Fb->Width - DstX; }
  if (Dx0 >= Dx1 || Dy0 >= Dy1) {
    return;
  }

  sharky_u32 SrcW = Glyph->Width;
  sharky_u32 SrcH = Glyph->Height;
  for (sharky_i32 Dy = Dy0; Dy < Dy1; Dy++) {
    sharky_i64 Sy256 = ((((sharky_i64)Dy * 2 + 1) * (sharky_i64)SrcH * 128) / (sharky_i64)DstH) - 128;
    if (Sy256 < 0) { Sy256 = 0; }
    sharky_u32 Sy0 = (sharky_u32)(Sy256 >> 8);
    if (Sy0 >= SrcH) { Sy0 = SrcH - 1u; }
    sharky_u32 Sy1 = (Sy0 + 1u < SrcH) ? (Sy0 + 1u) : (SrcH - 1u);
    sharky_u32 Fy = (sharky_u32)(Sy256 & 0xFF);

    if (Cached0 != Sy0) {
      SharkyDecodeRleRow (Glyph, Sy0, Row0);
      Cached0 = Sy0;
    }
    if (Cached1 != Sy1) {
      if (Sy1 == Sy0) {
        for (sharky_u32 i = 0u; i < SrcW; i++) { Row1[i] = Row0[i]; }
      } else {
        SharkyDecodeRleRow (Glyph, Sy1, Row1);
      }
      Cached1 = Sy1;
    }

    sharky_u32 *DstRow = Fb->Pixels + (sharky_usize)(DstY + Dy) * (sharky_usize)Fb->Stride + DstX;
    for (sharky_i32 Dx = Dx0; Dx < Dx1; Dx++) {
      sharky_i64 Sx256 = ((((sharky_i64)Dx * 2 + 1) * (sharky_i64)SrcW * 128) / (sharky_i64)DstW) - 128;
      if (Sx256 < 0) { Sx256 = 0; }
      sharky_u32 Sx0 = (sharky_u32)(Sx256 >> 8);
      if (Sx0 >= SrcW) { Sx0 = SrcW - 1u; }
      sharky_u32 Sx1 = (Sx0 + 1u < SrcW) ? (Sx0 + 1u) : (SrcW - 1u);
      sharky_u32 Fx = (sharky_u32)(Sx256 & 0xFF);

      sharky_u32 A00 = Row0[Sx0];
      sharky_u32 A10 = Row0[Sx1];
      sharky_u32 A01 = Row1[Sx0];
      sharky_u32 A11 = Row1[Sx1];
      sharky_u32 Top = A00 * (256u - Fx) + A10 * Fx;
      sharky_u32 Bot = A01 * (256u - Fx) + A11 * Fx;
      sharky_u32 A   = (Top * (256u - Fy) + Bot * Fy + 32768u) >> 16;
      if (A != 0u) {
        if (A > 255u) { A = 255u; }
        DstRow[Dx] = SharkyBlendRgb (Fb->Format, DstRow[Dx], FgHex, A);
      }
    }
  }
}

/* Binary search Inter kerning pair table (Q8.8 pixels). */
static inline sharky_i32
SharkyLookupKern256 (sharky_u8 Left, sharky_u8 Right)
{
  if (SHARKY_FONT_KERN_COUNT == 0u) {
    return 0;
  }
  sharky_u16 Key = (sharky_u16)(((sharky_u16)Left << 8) | (sharky_u16)Right);
  sharky_u32 Lo = 0u;
  sharky_u32 Hi = SHARKY_FONT_KERN_COUNT;
  while (Lo < Hi) {
    sharky_u32 Mid = Lo + ((Hi - Lo) >> 1);
    sharky_u16 Val = gSharkyItemKerns[Mid].Pair;
    if (Val == Key) {
      return (sharky_i32)gSharkyItemKerns[Mid].Kern256;
    }
    if (Val < Key) {
      Lo = Mid + 1u;
    } else {
      Hi = Mid;
    }
  }
  return 0;
}

static inline const SHARKY_ASCII_GLYPH *
SharkyAsciiGlyph (sharky_u8 Ch)
{
  if (Ch < SHARKY_FONT_ASCII_FIRST || Ch > SHARKY_FONT_ASCII_LAST) {
    Ch = (sharky_u8)'?';
  }
  return &gSharkyItemGlyphs[Ch - SHARKY_FONT_ASCII_FIRST];
}

/* Composite one Inter ASCII glyph at (DstX, DstY) using exact 1:1 native or bilinear scaling. */
static inline void
SharkyDrawAsciiGlyph (
  const SHARKY_FB          *Fb,
  const SHARKY_ASCII_GLYPH *G,
  sharky_i32                DstX,
  sharky_i32                DstY,
  sharky_u32                ScaleNum,
  sharky_u32                ScaleDen,
  sharky_u32                FgHex
  )
{
  if (G == NULL || G->Width == 0u || G->Height == 0u || G->Width > SHARKY_FONT_MAX_GLYPH_W) {
    return;
  }
  const sharky_u8  *Data    = gSharkyItemRleData + G->DataOffset;
  const sharky_u32 *RowOffs = gSharkyItemRowOffsets + G->RowOffIdx;

  if (ScaleNum == ScaleDen) {
    sharky_u8 RowBuf[SHARKY_FONT_MAX_GLYPH_W];
    sharky_i32 Sw = (sharky_i32)G->Width;
    sharky_i32 Sh = (sharky_i32)G->Height;
    sharky_i32 Y0 = (DstY < 0) ? -DstY : 0;
    sharky_i32 Y1 = Sh;
    if (DstY + Y1 > (sharky_i32)Fb->Height) { Y1 = (sharky_i32)Fb->Height - DstY; }
    sharky_i32 X0 = (DstX < 0) ? -DstX : 0;
    sharky_i32 X1 = Sw;
    if (DstX + X1 > (sharky_i32)Fb->Width) { X1 = (sharky_i32)Fb->Width - DstX; }
    if (X0 >= X1 || Y0 >= Y1) {
      return;
    }
    for (sharky_i32 Sy = Y0; Sy < Y1; Sy++) {
      SharkyDecodeRleStream (Data, G->DataSize, RowOffs[Sy], G->Width, RowBuf);
      sharky_u32 *DstRow = Fb->Pixels + (sharky_usize)(DstY + Sy) * (sharky_usize)Fb->Stride + DstX;
      for (sharky_i32 Sx = X0; Sx < X1; Sx++) {
        sharky_u8 A = RowBuf[Sx];
        if (A != 0u) {
          DstRow[Sx] = SharkyBlendRgb (Fb->Format, DstRow[Sx], FgHex, (sharky_u32)A);
        }
      }
    }
    return;
  }

  sharky_i32 DstW = SharkyScaleI32 ((sharky_i32)G->Width,  ScaleNum, ScaleDen);
  sharky_i32 DstH = SharkyScaleI32 ((sharky_i32)G->Height, ScaleNum, ScaleDen);
  if (DstW <= 0 || DstH <= 0) {
    return;
  }
  sharky_u8 Row0[SHARKY_FONT_MAX_GLYPH_W];
  sharky_u8 Row1[SHARKY_FONT_MAX_GLYPH_W];
  sharky_u32 Cached0 = 0xFFFFFFFFu;
  sharky_u32 Cached1 = 0xFFFFFFFFu;

  sharky_i32 Dy0 = (DstY < 0) ? -DstY : 0;
  sharky_i32 Dy1 = DstH;
  if (DstY + Dy1 > (sharky_i32)Fb->Height) { Dy1 = (sharky_i32)Fb->Height - DstY; }
  sharky_i32 Dx0 = (DstX < 0) ? -DstX : 0;
  sharky_i32 Dx1 = DstW;
  if (DstX + Dx1 > (sharky_i32)Fb->Width) { Dx1 = (sharky_i32)Fb->Width - DstX; }
  if (Dx0 >= Dx1 || Dy0 >= Dy1) {
    return;
  }

  sharky_u32 SrcW = G->Width;
  sharky_u32 SrcH = G->Height;
  for (sharky_i32 Dy = Dy0; Dy < Dy1; Dy++) {
    sharky_i64 Sy256 = ((((sharky_i64)Dy * 2 + 1) * (sharky_i64)SrcH * 128) / (sharky_i64)DstH) - 128;
    if (Sy256 < 0) { Sy256 = 0; }
    sharky_u32 Sy0 = (sharky_u32)(Sy256 >> 8);
    if (Sy0 >= SrcH) { Sy0 = SrcH - 1u; }
    sharky_u32 Sy1 = (Sy0 + 1u < SrcH) ? (Sy0 + 1u) : (SrcH - 1u);
    sharky_u32 Fy = (sharky_u32)(Sy256 & 0xFF);

    if (Cached0 != Sy0) {
      SharkyDecodeRleStream (Data, G->DataSize, RowOffs[Sy0], SrcW, Row0);
      Cached0 = Sy0;
    }
    if (Cached1 != Sy1) {
      if (Sy1 == Sy0) {
        for (sharky_u32 i = 0u; i < SrcW; i++) { Row1[i] = Row0[i]; }
      } else {
        SharkyDecodeRleStream (Data, G->DataSize, RowOffs[Sy1], SrcW, Row1);
      }
      Cached1 = Sy1;
    }

    sharky_u32 *DstRow = Fb->Pixels + (sharky_usize)(DstY + Dy) * (sharky_usize)Fb->Stride + DstX;
    for (sharky_i32 Dx = Dx0; Dx < Dx1; Dx++) {
      sharky_i64 Sx256 = ((((sharky_i64)Dx * 2 + 1) * (sharky_i64)SrcW * 128) / (sharky_i64)DstW) - 128;
      if (Sx256 < 0) { Sx256 = 0; }
      sharky_u32 Sx0 = (sharky_u32)(Sx256 >> 8);
      if (Sx0 >= SrcW) { Sx0 = SrcW - 1u; }
      sharky_u32 Sx1 = (Sx0 + 1u < SrcW) ? (Sx0 + 1u) : (SrcW - 1u);
      sharky_u32 Fx = (sharky_u32)(Sx256 & 0xFF);

      sharky_u32 A00 = Row0[Sx0];
      sharky_u32 A10 = Row0[Sx1];
      sharky_u32 A01 = Row1[Sx0];
      sharky_u32 A11 = Row1[Sx1];
      sharky_u32 Top = A00 * (256u - Fx) + A10 * Fx;
      sharky_u32 Bot = A01 * (256u - Fx) + A11 * Fx;
      sharky_u32 A   = (Top * (256u - Fy) + Bot * Fy + 32768u) >> 16;
      if (A != 0u) {
        if (A > 255u) { A = 255u; }
        DstRow[Dx] = SharkyBlendRgb (Fb->Format, DstRow[Dx], FgHex, A);
      }
    }
  }
}

/* Measure unscaled Inter ASCII string advance width in Q8.8 fixed-point pixels. */
static inline sharky_i32
SharkyMeasureAscii256 (const char *Text, sharky_u32 Len)
{
  sharky_i32 Total256 = 0;
  sharky_u8 Prev = 0u;
  for (sharky_u32 i = 0u; i < Len && Text[i] != '\0'; i++) {
    sharky_u8 Ch = (sharky_u8)Text[i];
    if (Ch < SHARKY_FONT_ASCII_FIRST || Ch > SHARKY_FONT_ASCII_LAST) {
      Ch = (sharky_u8)'?';
    }
    if (Prev != 0u) {
      Total256 += SharkyLookupKern256 (Prev, Ch);
    }
    Total256 += (sharky_i32)SharkyAsciiGlyph (Ch)->Advance256;
    Prev = Ch;
  }
  return Total256;
}

/* Draw any dynamic ASCII string in Inter Medium, optically centered on CenterY,
 * with native FreeType kerning and automatic "..." ellipsis truncation if > MaxW. */
static inline void
SharkyDrawAsciiString (
  const SHARKY_FB *Fb,
  const char      *Text,
  sharky_i32       DstX,
  sharky_i32       CenterY,
  sharky_i32       MaxW,
  sharky_u32       ScaleNum,
  sharky_u32       ScaleDen,
  sharky_u32       FgHex
  )
{
  if (Fb == NULL || Fb->Pixels == NULL || Text == NULL || Text[0] == '\0' || MaxW <= 0) {
    return;
  }

  /* Copy into bounded scratch buffer and apply "..." truncation if exceeding MaxW */
  char RenderBuf[SHARKY_MENU_LABEL_MAX + 4u];
  sharky_u32 Len = 0u;
  while (Text[Len] != '\0' && Len < SHARKY_MENU_LABEL_MAX - 1u) {
    RenderBuf[Len] = Text[Len];
    Len++;
  }
  RenderBuf[Len] = '\0';

  sharky_i32 MaxSrc256 = (ScaleNum > 0u)
                           ? (sharky_i32)(((sharky_i64)MaxW * (sharky_i64)ScaleDen * 256) / (sharky_i64)ScaleNum)
                           : (MaxW * 256);
  if (SharkyMeasureAscii256 (RenderBuf, Len) > MaxSrc256) {
    sharky_i32 Ellipsis256 = SharkyMeasureAscii256 ("...", 3u);
    sharky_u32 FitLen = Len;
    while (FitLen > 0u && SharkyMeasureAscii256 (RenderBuf, FitLen) + Ellipsis256 > MaxSrc256) {
      FitLen--;
    }
    /* Trim trailing space before ellipsis for clean visual rhythm */
    while (FitLen > 0u && RenderBuf[FitLen - 1u] == ' ') {
      FitLen--;
    }
    RenderBuf[FitLen + 0u] = '.';
    RenderBuf[FitLen + 1u] = '.';
    RenderBuf[FitLen + 2u] = '.';
    RenderBuf[FitLen + 3u] = '\0';
    Len = FitLen + 3u;
  }

  sharky_i32 Pen256 = 0;
  sharky_u8 Prev = 0u;
  for (sharky_u32 i = 0u; i < Len; i++) {
    sharky_u8 Ch = (sharky_u8)RenderBuf[i];
    if (Ch < SHARKY_FONT_ASCII_FIRST || Ch > SHARKY_FONT_ASCII_LAST) {
      Ch = (sharky_u8)'?';
    }
    if (Prev != 0u) {
      Pen256 += SharkyLookupKern256 (Prev, Ch);
    }
    const SHARKY_ASCII_GLYPH *G = SharkyAsciiGlyph (Ch);
    if (G->Width > 0u && G->Height > 0u) {
      sharky_i32 SrcX256 = Pen256 + ((sharky_i32)G->BearingX << 8);
      sharky_i32 Gx = DstX + ((SharkyScaleI32 (SrcX256, ScaleNum, ScaleDen) + 128) >> 8);
      sharky_i32 Gy = CenterY + SharkyScaleI32 ((sharky_i32)G->BearingY, ScaleNum, ScaleDen);
      SharkyDrawAsciiGlyph (Fb, G, Gx, Gy, ScaleNum, ScaleDen, FgHex);
    }
    Pen256 += (sharky_i32)G->Advance256;
    Prev = Ch;
  }
}

/* Horizontally centred dynamic ASCII text (used for eyebrow / subtitle). */
static inline void
SharkyDrawCenteredAscii (
  const SHARKY_FB *Fb,
  const char      *Text,
  sharky_i32       CenterX,
  sharky_i32       CenterY,
  sharky_u32       ScaleNum,
  sharky_u32       ScaleDen,
  sharky_u32       FgHex
  )
{
  sharky_u32 Len = 0u;
  while (Text[Len] != '\0') { Len++; }
  sharky_i32 W256 = SharkyMeasureAscii256 (Text, Len);
  sharky_i32 WPx = (SharkyScaleI32 (W256, ScaleNum, ScaleDen) + 128) >> 8;
  SharkyDrawAsciiString (Fb, Text, CenterX - WPx / 2, CenterY, 4096, ScaleNum, ScaleDen, FgHex);
}



/* ---- Aurora Night / Sugar raster kit ----------------------------------- */

/* Blit a straight-alpha RGBA8 image (nearest-neighbour for scaled sizes). */
static inline void
SharkyBlitSugarImage (
  const SHARKY_FB               *Fb,
  const SHARKY_SUGAR_RGBA_IMAGE *Img,
  sharky_i32                     DstX,
  sharky_i32                     DstY,
  sharky_u32                     ScaleNum,
  sharky_u32                     ScaleDen
  )
{
  if (Fb == NULL || Fb->Pixels == NULL || Img == NULL || Img->Pixels == NULL ||
      Img->Width == 0u || Img->Height == 0u) {
    return;
  }
  sharky_i32 DstW = SharkyScaleI32 ((sharky_i32)Img->Width,  ScaleNum, ScaleDen);
  sharky_i32 DstH = SharkyScaleI32 ((sharky_i32)Img->Height, ScaleNum, ScaleDen);
  if (DstW <= 0 || DstH <= 0) { return; }
  sharky_i32 Dy0 = (DstY < 0) ? -DstY : 0;
  sharky_i32 Dy1 = DstH;
  if (DstY + Dy1 > (sharky_i32)Fb->Height) { Dy1 = (sharky_i32)Fb->Height - DstY; }
  sharky_i32 Dx0 = (DstX < 0) ? -DstX : 0;
  sharky_i32 Dx1 = DstW;
  if (DstX + DstW > (sharky_i32)Fb->Width) { Dx1 = (sharky_i32)Fb->Width - DstX; }
  if (Dx0 >= Dx1 || Dy0 >= Dy1) { return; }
  for (sharky_i32 Dy = Dy0; Dy < Dy1; Dy++) {
    sharky_i32 Sy = (sharky_i32)(((sharky_i64)Dy * (sharky_i64)Img->Height) / DstH);
    if (Sy >= (sharky_i32)Img->Height) { Sy = (sharky_i32)Img->Height - 1; }
    const sharky_u8 *SRow = Img->Pixels + (sharky_usize)Sy * (sharky_usize)Img->Width * 4u;
    sharky_u32 *DRow = Fb->Pixels + (sharky_usize)(DstY + Dy) * Fb->Stride + DstX;
    for (sharky_i32 Dx = Dx0; Dx < Dx1; Dx++) {
      sharky_i32 Sx = (sharky_i32)(((sharky_i64)Dx * (sharky_i64)Img->Width) / DstW);
      if (Sx >= (sharky_i32)Img->Width) { Sx = (sharky_i32)Img->Width - 1; }
      const sharky_u8 *S = SRow + (sharky_usize)Sx * 4u;
      sharky_u32 A = S[3];
      if (A == 0u) { continue; }
      sharky_u32 Hex = ((sharky_u32)S[0] << 16) | ((sharky_u32)S[1] << 8) | (sharky_u32)S[2];
      DRow[Dx] = SharkyBlendRgb (Fb->Format, DRow[Dx], Hex, A);
    }
  }
}

/* Composite an 8-bit alpha mask (up to SHARKY_SUGAR_MASK_MAX_W wide) with
 * bilinear scaling. */
static inline void
SharkyDrawSugarMaskRun (
  const SHARKY_FB        *Fb,
  const SHARKY_GLYPH_RUN *Glyph,
  sharky_i32              DstX,
  sharky_i32              DstY,
  sharky_u32              ScaleNum,
  sharky_u32              ScaleDen,
  sharky_u32              FgHex
  )
{
  if (Fb == NULL || Fb->Pixels == NULL || Glyph == NULL ||
      Glyph->Width == 0u || Glyph->Height == 0u || Glyph->Width > SHARKY_SUGAR_MASK_MAX_W) {
    return;
  }
  sharky_i32 DstW = SharkyScaleI32 ((sharky_i32)Glyph->Width,  ScaleNum, ScaleDen);
  sharky_i32 DstH = SharkyScaleI32 ((sharky_i32)Glyph->Height, ScaleNum, ScaleDen);
  if (DstW <= 0 || DstH <= 0) { return; }

  sharky_u8 Row0[SHARKY_SUGAR_MASK_MAX_W];
  sharky_u8 Row1[SHARKY_SUGAR_MASK_MAX_W];
  sharky_u32 Cached0 = 0xFFFFFFFFu;
  sharky_u32 Cached1 = 0xFFFFFFFFu;

  sharky_i32 Dy0 = (DstY < 0) ? -DstY : 0;
  sharky_i32 Dy1 = DstH;
  if (DstY + Dy1 > (sharky_i32)Fb->Height) { Dy1 = (sharky_i32)Fb->Height - DstY; }
  sharky_i32 Dx0 = (DstX < 0) ? -DstX : 0;
  sharky_i32 Dx1 = DstW;
  if (DstX + DstW > (sharky_i32)Fb->Width) { Dx1 = (sharky_i32)Fb->Width - DstX; }
  if (Dx0 >= Dx1 || Dy0 >= Dy1) { return; }

  sharky_u32 SrcW = Glyph->Width;
  sharky_u32 SrcH = Glyph->Height;
  for (sharky_i32 Dy = Dy0; Dy < Dy1; Dy++) {
    sharky_i64 Sy256 = ((((sharky_i64)Dy * 2 + 1) * (sharky_i64)SrcH * 128) / (sharky_i64)DstH) - 128;
    if (Sy256 < 0) { Sy256 = 0; }
    sharky_u32 Sy0 = (sharky_u32)(Sy256 >> 8);
    if (Sy0 >= SrcH) { Sy0 = SrcH - 1u; }
    sharky_u32 Sy1 = (Sy0 + 1u < SrcH) ? (Sy0 + 1u) : (SrcH - 1u);
    sharky_u32 Fy = (sharky_u32)(Sy256 & 0xFF);

    if (Cached0 != Sy0) {
      SharkyDecodeRleRow (Glyph, Sy0, Row0);
      Cached0 = Sy0;
    }
    if (Cached1 != Sy1) {
      if (Sy1 == Sy0) {
        for (sharky_u32 i = 0u; i < SrcW; i++) { Row1[i] = Row0[i]; }
      } else {
        SharkyDecodeRleRow (Glyph, Sy1, Row1);
      }
      Cached1 = Sy1;
    }

    sharky_u32 *DstRow = Fb->Pixels + (sharky_usize)(DstY + Dy) * (sharky_usize)Fb->Stride + DstX;
    for (sharky_i32 Dx = Dx0; Dx < Dx1; Dx++) {
      sharky_i64 Sx256 = ((((sharky_i64)Dx * 2 + 1) * (sharky_i64)SrcW * 128) / (sharky_i64)DstW) - 128;
      if (Sx256 < 0) { Sx256 = 0; }
      sharky_u32 Sx0 = (sharky_u32)(Sx256 >> 8);
      if (Sx0 >= SrcW) { Sx0 = SrcW - 1u; }
      sharky_u32 Sx1 = (Sx0 + 1u < SrcW) ? (Sx0 + 1u) : (SrcW - 1u);
      sharky_u32 Fx = (sharky_u32)(Sx256 & 0xFF);

      sharky_u32 A00 = Row0[Sx0];
      sharky_u32 A10 = Row0[Sx1];
      sharky_u32 A01 = Row1[Sx0];
      sharky_u32 A11 = Row1[Sx1];
      sharky_u32 Top = A00 * (256u - Fx) + A10 * Fx;
      sharky_u32 Bot = A01 * (256u - Fx) + A11 * Fx;
      sharky_u32 A   = (Top * (256u - Fy) + Bot * Fy + 32768u) >> 16;
      if (A != 0u) {
        if (A > 255u) { A = 255u; }
        DstRow[Dx] = SharkyBlendRgb (Fb->Format, DstRow[Dx], FgHex, A);
      }
    }
  }
}

/* Draw a generated typography mask at its design-space position. */
static inline void
SharkyDrawSugarGlyph (
  const SHARKY_FB          *Fb,
  const SHARKY_MENU_LAYOUT *L,
  const SHARKY_SUGAR_GLYPH *G,
  sharky_u32                FgHex
  )
{
  if (G == NULL || G->Glyph == NULL) { return; }
  sharky_i32 DstX = L->LeftX + SharkyScaleI32 (G->X, L->ScaleNum, L->ScaleDen);
  sharky_i32 DstY = L->TopY  + SharkyScaleI32 (G->Y, L->ScaleNum, L->ScaleDen);
  SharkyDrawSugarMaskRun (Fb, G->Glyph, DstX, DstY, L->ScaleNum, L->ScaleDen, FgHex);
}

/* Blend an anti-aliased rounded rectangle: solid fill, or an outline ring. */
static inline void
SharkySugarRRectBlend (
  const SHARKY_FB *Fb,
  sharky_i32       X,
  sharky_i32       Y,
  sharky_i32       W,
  sharky_i32       H,
  sharky_i64       Radius256,
  sharky_u32       Hex,
  sharky_u32       Alpha255,
  sharky_u32       OutlineOnly,
  sharky_i64       OutlineWidth256
  )
{
  if (Fb == NULL || Fb->Pixels == NULL || W <= 0 || H <= 0 || Alpha255 == 0u) { return; }
  sharky_i64 Hx256  = (sharky_i64)W << 7;
  sharky_i64 Hy256  = (sharky_i64)H << 7;
  sharky_i64 Cx256  = ((sharky_i64)X << 8) + Hx256;
  sharky_i64 Cy256  = ((sharky_i64)Y << 8) + Hy256;
  sharky_i64 R256   = Radius256;
  if (R256 > Hx256) { R256 = Hx256; }
  if (R256 > Hy256) { R256 = Hy256; }
  sharky_i32 X0 = X - 2;
  sharky_i32 Y0 = Y - 2;
  sharky_i32 X1 = X + W + 2;
  sharky_i32 Y1 = Y + H + 2;
  if (X0 < 0) { X0 = 0; }
  if (Y0 < 0) { Y0 = 0; }
  if (X1 > (sharky_i32)Fb->Width)  { X1 = (sharky_i32)Fb->Width; }
  if (Y1 > (sharky_i32)Fb->Height) { Y1 = (sharky_i32)Fb->Height; }
  for (sharky_i32 Py = Y0; Py < Y1; Py++) {
    sharky_u32 *Row = Fb->Pixels + (sharky_usize)Py * Fb->Stride;
    for (sharky_i32 Px = X0; Px < X1; Px++) {
      sharky_i64 D = SharkyRoundedRectSdf256 (Px, Py, Cx256, Cy256, Hx256, Hy256, R256);
      sharky_i32 Cov = SharkyClampCov255 (D);
      if (Cov <= 0) { continue; }
      if (OutlineOnly) {
        sharky_i32 Inner = SharkyClampCov255 (D + OutlineWidth256);
        Cov -= Inner;
        if (Cov <= 0) { continue; }
      }
      sharky_u32 A = ((sharky_u32)Cov * Alpha255 + 127u) / 255u;
      if (A == 0u) { continue; }
      Row[Px] = SharkyBlendRgb (Fb->Format, Row[Px], Hex, A);
    }
  }
}

/* Bottom countdown hairline geometry (shared by the card renderer and the
 * incremental hairline refresh so both are pixel-identical). */
typedef struct {
  sharky_i32 InsetX;
  sharky_i32 MaxW;
  sharky_i32 W;
  sharky_i32 X0;
  sharky_i32 X1;
  sharky_i32 Y0;
  sharky_i32 Y1;
  sharky_i32 Show;
} SHARKY_SUGAR_HAIR;

static inline void
SharkySugarHairGeom (
  const SHARKY_MENU_LAYOUT *L,
  const SHARKY_RECT        *R,
  sharky_u32                ProgressPermille,
  SHARKY_SUGAR_HAIR        *Out
  )
{
  if (ProgressPermille > 1000u) { ProgressPermille = 1000u; }
  Out->InsetX = L->PillInsetX;
  Out->MaxW = R->W - 2 * Out->InsetX;
  if (Out->MaxW < 0) { Out->MaxW = 0; }
  Out->W = (sharky_i32)(((sharky_i64)Out->MaxW * (sharky_i64)ProgressPermille + 500) / 1000);
  Out->Show = (ProgressPermille > 0u && Out->W >= L->HairlineHeight) ? 1 : 0;
  sharky_i32 GapBot = SharkyScaleI32 (8, L->ScaleNum, L->ScaleDen);
  if (GapBot < 4) { GapBot = 4; }
  Out->Y1 = R->Y + R->H - GapBot;
  Out->Y0 = Out->Y1 - L->HairlineHeight;
  Out->X0 = R->X + Out->InsetX;
  Out->X1 = Out->X0 + Out->W;
}

/* Blit the 256-colour indexed mascot illustration (per-row PackBits RLE). */
static inline void
SharkyBlitSugarArt (
  const SHARKY_FB                  *Fb,
  const SHARKY_SUGAR_INDEXED_IMAGE *Img,
  sharky_i32                        DstX,
  sharky_i32                        DstY,
  sharky_u32                        ScaleNum,
  sharky_u32                        ScaleDen
  )
{
  if (Fb == NULL || Fb->Pixels == NULL || Img == NULL || Img->Data == NULL ||
      Img->Palette == NULL || Img->Width == 0u || Img->Height == 0u ||
      Img->Width > SHARKY_SUGAR_ART_W) {
    return;
  }
  sharky_i32 DstW = SharkyScaleI32 ((sharky_i32)Img->Width,  ScaleNum, ScaleDen);
  sharky_i32 DstH = SharkyScaleI32 ((sharky_i32)Img->Height, ScaleNum, ScaleDen);
  if (DstW <= 0 || DstH <= 0) { return; }
  sharky_i32 Dy0 = (DstY < 0) ? -DstY : 0;
  sharky_i32 Dy1 = DstH;
  if (DstY + Dy1 > (sharky_i32)Fb->Height) { Dy1 = (sharky_i32)Fb->Height - DstY; }
  sharky_i32 Dx0 = (DstX < 0) ? -DstX : 0;
  sharky_i32 Dx1 = DstW;
  if (DstX + DstW > (sharky_i32)Fb->Width) { Dx1 = (sharky_i32)Fb->Width - DstX; }
  if (Dx0 >= Dx1 || Dy0 >= Dy1) { return; }

  sharky_u8 IdxRow[SHARKY_SUGAR_ART_W];
  sharky_u32 Cached = 0xFFFFFFFFu;
  for (sharky_i32 Dy = Dy0; Dy < Dy1; Dy++) {
    sharky_u32 Sy = (sharky_u32)(((sharky_i64)Dy * (sharky_i64)Img->Height) / DstH);
    if (Sy >= Img->Height) { Sy = Img->Height - 1u; }
    if (Cached != Sy) {
      SharkyDecodeRleStream (Img->Data, Img->DataSize, Img->RowOffsets[Sy], Img->Width, IdxRow);
      Cached = Sy;
    }
    sharky_u32 *DRow = Fb->Pixels + (sharky_usize)(DstY + Dy) * Fb->Stride + DstX;
    for (sharky_i32 Dx = Dx0; Dx < Dx1; Dx++) {
      sharky_u32 Sx = (sharky_u32)(((sharky_i64)Dx * (sharky_i64)Img->Width) / DstW);
      if (Sx >= Img->Width) { Sx = Img->Width - 1u; }
      sharky_u32 Pal = Img->Palette[IdxRow[Sx]];
      sharky_u32 A = (Pal >> 24) & 0xFFu;
      if (A == 0u) { continue; }
      DRow[Dx] = SharkyBlendRgb (Fb->Format, DRow[Dx], Pal & 0x00FFFFFFu, A);
    }
  }
}

/* Single source of truth for the composited colour of one card pixel. */
static inline sharky_u32
SharkySugarCardColor (
  const SHARKY_FB          *Fb,
  const SHARKY_MENU_LAYOUT *L,
  sharky_u32                Index,
  sharky_u32                IsSelected,
  sharky_u32                ProgressPermille,
  sharky_i32                Px,
  sharky_i32                Py
  )
{
  const SHARKY_RECT *R = &L->CardRect[Index];
  sharky_i64 Cx256 = (((sharky_i64)R->X * 2 + (sharky_i64)R->W) << 7);
  sharky_i64 Cy256 = (((sharky_i64)R->Y * 2 + (sharky_i64)R->H) << 7);
  sharky_i64 Hx256 = (sharky_i64)R->W << 7;
  sharky_i64 Hy256 = (sharky_i64)R->H << 7;
  sharky_i64 Rad256 = (sharky_i64)L->CardRadius256;
  sharky_i64 Bw256  = (sharky_i64)L->BorderWidth256;
  if (!IsSelected) {
    Bw256 >>= 1;
    if (Bw256 < 128) { Bw256 = 128; }
  }

  sharky_u32 BPx = SharkyBackdropPx (Fb, Px, Py);
  sharky_i64 D = SharkyRoundedRectSdf256 (Px, Py, Cx256, Cy256, Hx256, Hy256, Rad256);
  sharky_i32 OuterCov = SharkyClampCov255 (D);
  if (OuterCov == 0) {
    if (IsSelected) {
      sharky_i32 M = L->GlowMargin;
      if (M < 2) { M = 2; }
      sharky_i64 GlowLimit = (sharky_i64)M << 8;
      if (D < GlowLimit) {
        sharky_i64 Range = GlowLimit - D;
        sharky_u32 F = (sharky_u32)((Range * 1024) / GlowLimit);
        sharky_u32 A = (sharky_u32)(((sharky_u64)F * F >> 10) * 130u >> 10);
        if (A > 0u) {
          BPx = SharkyBlendRgb (Fb->Format, BPx, SHARKY_COL_CARD_SEL_GLOW, A);
        }
      }
    }
    return BPx;
  }

  sharky_i32 Tg = 0;
  if (R->H > 1) {
    Tg = (sharky_i32)(((sharky_i64)(Py - R->Y) * 255) / (sharky_i64)(R->H - 1));
  }
  if (Tg < 0) { Tg = 0; }
  if (Tg > 255) { Tg = 255; }

  sharky_u32 BorderHex = IsSelected
      ? SharkyMixHex (SHARKY_COL_CARD_SEL_BD, SHARKY_COL_CARD_SEL_BD2, (sharky_u32)Tg)
      : SHARKY_COL_CARD_UNS_BD;
  sharky_u32 Col = SharkyBlendRgb (Fb->Format, BPx, BorderHex, (sharky_u32)OuterCov);
  sharky_i32 InnerCov = SharkyClampCov255 (D + Bw256);
  if (InnerCov > 0) {
    sharky_u32 GlassHex = IsSelected
        ? SharkyMixHex (SHARKY_COL_CARD_SEL_BG, SHARKY_COL_CARD_SEL_BG2, (sharky_u32)Tg)
        : SharkyMixHex (SHARKY_COL_CARD_UNS_BG, SHARKY_COL_CARD_UNS_BG2, (sharky_u32)Tg);
    sharky_u32 Alpha = IsSelected ? SHARKY_CARD_SEL_ALPHA : SHARKY_CARD_UNS_ALPHA;
    sharky_u32 GlassPx = SharkyBlendRgb (Fb->Format, BPx, GlassHex, Alpha);
    Col = SharkyMixPx (Fb->Format, Col, GlassPx, (sharky_u32)InnerCov);

    if (IsSelected) {
      SHARKY_SUGAR_HAIR Hh;
      SharkySugarHairGeom (L, R, ProgressPermille, &Hh);
      if (Hh.Show && Py >= (Hh.Y0 - 2) && Py < (Hh.Y1 + 2) &&
          Px >= (Hh.X0 - 2) && Px < (Hh.X1 + 2)) {
        sharky_i64 HairCx256 = (((sharky_i64)Hh.X0 * 2 + (sharky_i64)Hh.W) << 7);
        sharky_i64 HairCy256 = (((sharky_i64)Hh.Y0 * 2 + (sharky_i64)L->HairlineHeight) << 7);
        sharky_i64 HairHx256 = (sharky_i64)Hh.W << 7;
        sharky_i64 HairHy256 = (sharky_i64)L->HairlineHeight << 7;
        sharky_i64 Hd = SharkyRoundedRectSdf256 (Px, Py, HairCx256, HairCy256,
                                                 HairHx256, HairHy256, HairHy256);
        sharky_i32 HairCov = SharkyClampCov255 (Hd);
        if (HairCov > 0) {
          sharky_u32 EffCov = ((sharky_u32)HairCov * (sharky_u32)InnerCov + 127u) / 255u;
          Col = SharkyBlendRgb (Fb->Format, Col, SHARKY_COL_ACCENT, EffCov);
        }
      }
    }
  }
  return Col;
}

/* Draw one Aurora Night glass card (pixels) plus its icon, title, subtitle,
 * optional default chip and the selected check badge. */
static inline void
SharkyDrawCard (
  const SHARKY_FB          *Fb,
  const SHARKY_MENU_LAYOUT *L,
  sharky_u32                Index,
  sharky_u32                IsSelected,
  sharky_u32                ProgressPermille
  )
{
  if (Fb == NULL || Fb->Pixels == NULL || L == NULL || Index >= L->ItemCount) {
    return;
  }
  const SHARKY_RECT *R = &L->CardRect[Index];
  sharky_i32 M = L->GlowMargin;
  if (M < 2) { M = 2; }
  sharky_i32 X0 = R->X - M;
  sharky_i32 Y0 = R->Y - M;
  sharky_i32 X1 = R->X + R->W + M;
  sharky_i32 Y1 = R->Y + R->H + M;
  if (X0 < 0) { X0 = 0; }
  if (Y0 < 0) { Y0 = 0; }
  if (X1 > (sharky_i32)Fb->Width)  { X1 = (sharky_i32)Fb->Width; }
  if (Y1 > (sharky_i32)Fb->Height) { Y1 = (sharky_i32)Fb->Height; }

  for (sharky_i32 Py = Y0; Py < Y1; Py++) {
    sharky_u32 *Row = Fb->Pixels + (sharky_usize)Py * Fb->Stride;
    for (sharky_i32 Px = X0; Px < X1; Px++) {
      Row[Px] = SharkySugarCardColor (Fb, L, Index, IsSelected, ProgressPermille, Px, Py);
    }
  }

  /* OS icon tile (118x118 design pixels, RGBA) */
  const SHARKY_SUGAR_RGBA_IMAGE *IconImg = &gSharkySugarImageIconWin;
  if (Index == 1u) {
    IconImg = &gSharkySugarImageIconHyper;
  } else if (Index >= 2u) {
    IconImg = &gSharkySugarImageIconFast;
  }
  SharkyBlitSugarImage (Fb, IconImg,
                        R->X + SharkyScaleI32 (40, L->ScaleNum, L->ScaleDen),
                        R->Y + SharkyScaleI32 (44, L->ScaleNum, L->ScaleDen),
                        L->ScaleNum, L->ScaleDen);

  /* Dynamic OS name in Inter SemiBold */
  sharky_i32 Tx       = R->X + L->TextInsetX;
  sharky_i32 CenterY  = R->Y + SharkyScaleI32 (79, L->ScaleNum, L->ScaleDen);
  sharky_i32 MaxTextW = R->W - L->TextInsetX - L->TextRightPad;
  sharky_u32 TxHex    = IsSelected ? SHARKY_COL_CARD_SEL_TX : SHARKY_COL_CARD_UNS_TX;
  SharkyDrawAsciiString (Fb, L->Labels[Index], Tx, CenterY, MaxTextW,
                         L->ScaleNum, L->ScaleDen, TxHex);

  /* Small "默认" pill after the name of the default boot entry */
  if (Index == gSharkyMenuDefaultIndex) {
    sharky_u32 Len = 0u;
    while (Len < SHARKY_MENU_LABEL_MAX && L->Labels[Index][Len] != '\0') { Len++; }
    sharky_i32 W256 = SharkyMeasureAscii256 (L->Labels[Index], Len);
    sharky_i32 NameW = (SharkyScaleI32 (W256, L->ScaleNum, L->ScaleDen) + 128) >> 8;
    sharky_i32 ChipX = Tx + NameW + SharkyScaleI32 (22, L->ScaleNum, L->ScaleDen);
    sharky_i32 ChipY = R->Y + SharkyScaleI32 (77, L->ScaleNum, L->ScaleDen);
    sharky_i32 MaskW = (sharky_i32)gSharkySugarGlyphDefaultChip.Glyph->Width;
    sharky_i32 MaskH = (sharky_i32)gSharkySugarGlyphDefaultChip.Glyph->Height;
    sharky_i32 ChipW = SharkyScaleI32 (MaskW + 30, L->ScaleNum, L->ScaleDen);
    sharky_i32 ChipH = SharkyScaleI32 (40, L->ScaleNum, L->ScaleDen);
    if (ChipX + ChipW < R->X + R->W - 8) {
      sharky_i64 Rad256 = (sharky_i64)ChipH << 7;
      SharkySugarRRectBlend (Fb, ChipX, ChipY, ChipW, ChipH, Rad256, 0xFFFFFFu, 36u, 0u, 0);
      SharkySugarRRectBlend (Fb, ChipX, ChipY, ChipW, ChipH, Rad256, 0xFFFFFFu, 120u, 1u,
                             (sharky_i64)SharkyScaleI32 (2, L->ScaleNum, L->ScaleDen) * 256);
      sharky_i32 DW = SharkyScaleI32 (MaskW, L->ScaleNum, L->ScaleDen);
      sharky_i32 DH = SharkyScaleI32 (MaskH, L->ScaleNum, L->ScaleDen);
      SharkyDrawSugarMaskRun (Fb, gSharkySugarGlyphDefaultChip.Glyph,
                              ChipX + (ChipW - DW) / 2, ChipY + (ChipH - DH) / 2,
                              L->ScaleNum, L->ScaleDen, 0xF4F0FFu);
    }
  }

  /* Pre-rendered sub-caption (three layouts cover the shipped menu) */
  if (Index < 3u) {
    const SHARKY_SUGAR_GLYPH *SubG = &gSharkySugarGlyphCardSub0;
    if (Index == 1u) { SubG = &gSharkySugarGlyphCardSub1; }
    else if (Index == 2u) { SubG = &gSharkySugarGlyphCardSub2; }
    SharkyDrawSugarGlyph (Fb, L, SubG, IsSelected ? SHARKY_COL_SUB_SEL : SHARKY_COL_SUB_UNS);
  }

  /* Selected check badge (white circle + tick, RGBA 60x60) */
  if (IsSelected) {
    sharky_i32 Half = SharkyScaleI32 (30, L->ScaleNum, L->ScaleDen);
    sharky_i32 Ckx = R->X + SharkyScaleI32 (926, L->ScaleNum, L->ScaleDen) - Half;
    sharky_i32 Cky = R->Y + SharkyScaleI32 (103, L->ScaleNum, L->ScaleDen) - Half;
    SharkyBlitSugarImage (Fb, &gSharkySugarImageCheck, Ckx, Cky, L->ScaleNum, L->ScaleDen);
  }
}

/* Redraw ONLY the bottom countdown hairline band of the selected card.
 * Uses the same per-pixel function as the full card render (bit-exact) and
 * reports the exact dirty rectangle (height <= HairlineHeight + 4 <= 16). */
static inline void
SharkyMenuUpdateHairline (
  const SHARKY_FB          *Fb,
  const SHARKY_MENU_LAYOUT *L,
  sharky_u32                Selected,
  sharky_u32                ProgressPermille,
  SHARKY_RECT              *OutDirtyRect
  )
{
  if (OutDirtyRect != NULL) {
    OutDirtyRect->X = 0; OutDirtyRect->Y = 0; OutDirtyRect->W = 0; OutDirtyRect->H = 0;
  }
  if (Fb == NULL || Fb->Pixels == NULL || L == NULL) { return; }
  sharky_u32 Count = L->ItemCount;
  if (Count == 0u || Count > SHARKY_MENU_MAX_ITEMS) { Count = SHARKY_MENU_ITEM_COUNT; }
  if (Selected >= Count) { Selected = 0u; }
  const SHARKY_RECT *R = &L->CardRect[Selected];

  SHARKY_SUGAR_HAIR Hh;
  SharkySugarHairGeom (L, R, ProgressPermille, &Hh);
  if (Hh.MaxW <= 0) { return; }

  sharky_i32 DirtyX0 = Hh.X0 - 2;
  sharky_i32 DirtyX1 = Hh.X0 + Hh.MaxW + 2;
  sharky_i32 DirtyY0 = Hh.Y0 - 2;
  sharky_i32 DirtyY1 = Hh.Y1 + 2;
  if (DirtyX0 < 0) { DirtyX0 = 0; }
  if (DirtyY0 < 0) { DirtyY0 = 0; }
  if (DirtyX1 > (sharky_i32)Fb->Width)  { DirtyX1 = (sharky_i32)Fb->Width; }
  if (DirtyY1 > (sharky_i32)Fb->Height) { DirtyY1 = (sharky_i32)Fb->Height; }
  if (DirtyX0 >= DirtyX1 || DirtyY0 >= DirtyY1) { return; }

  for (sharky_i32 Py = DirtyY0; Py < DirtyY1; Py++) {
    sharky_u32 *Row = Fb->Pixels + (sharky_usize)Py * Fb->Stride;
    for (sharky_i32 Px = DirtyX0; Px < DirtyX1; Px++) {
      Row[Px] = SharkySugarCardColor (Fb, L, Selected, 1u, ProgressPermille, Px, Py);
    }
  }

  if (OutDirtyRect != NULL) {
    OutDirtyRect->X = DirtyX0;
    OutDirtyRect->Y = DirtyY0;
    OutDirtyRect->W = DirtyX1 - DirtyX0;
    OutDirtyRect->H = DirtyY1 - DirtyY0;
  }
}

/* Clear the ENTIRE framebuffer (including any scanline stride padding) to pure solid black (0x00000000). */
static inline void
SharkyMenuClearFramebuffer (const SHARKY_FB *Fb)
{
  if (Fb == NULL || Fb->Pixels == NULL || Fb->Height == 0u || Fb->Stride == 0u) {
    return;
  }
  sharky_usize TotalPixels = (sharky_usize)Fb->Height * (sharky_usize)Fb->Stride;
  for (sharky_usize i = 0u; i < TotalPixels; i++) {
    Fb->Pixels[i] = 0x00000000u;
  }
}

/* Render ONLY the option cards (fast dirty-rect update on key press or countdown tick). */
static inline void
SharkyMenuRenderCards (
  const SHARKY_FB          *Fb,
  const SHARKY_MENU_LAYOUT *L,
  sharky_u32                Selected,
  sharky_u32                ProgressPermille
  )
{
  if (Fb == NULL || Fb->Pixels == NULL || L == NULL) {
    return;
  }
  sharky_u32 Count = L->ItemCount;
  if (Count == 0u || Count > SHARKY_MENU_MAX_ITEMS) {
    Count = SHARKY_MENU_ITEM_COUNT;
  }
  if (Selected >= Count) {
    Selected = 0u;
  }
  for (sharky_u32 i = 0u; i < Count; i++) {
    sharky_u32 IsSel = (i == Selected) ? 1u : 0u;
    SharkyDrawCard (Fb, L, i, IsSel, IsSel ? ProgressPermille : 0u);
  }
}

/* Full-screen render of the Aurora Night / Sugar Sharky Boot Menu with
 * arbitrary dynamic ASCII OS labels (1..6 cards). */
static inline void
SharkyMenuRenderDynamic (
  const SHARKY_FB    *Fb,
  sharky_u32          ItemCount,
  const char *const  *Labels,
  sharky_u32          Selected,
  sharky_u32          ProgressPermille,
  SHARKY_MENU_LAYOUT *OutLayout
  )
{
  if (Fb == NULL || Fb->Pixels == NULL || Fb->Width == 0u || Fb->Height == 0u || Fb->Stride < Fb->Width) {
    return;
  }
  SHARKY_MENU_LAYOUT Local;
  SHARKY_MENU_LAYOUT *L = (OutLayout != NULL) ? OutLayout : &Local;
  SharkyComputeLayoutDynamic (Fb->Width, Fb->Height, ItemCount, Labels, L);

  /* 1. Night-sky backdrop */
  SharkyFillBackdrop (Fb);

  /* 1b. Mascot illustration (1130x2032 design pixels, right edge) */
  SharkyBlitSugarArt (Fb, &gSharkySugarArt,
                      L->LeftX + SharkyScaleI32 (1898, L->ScaleNum, L->ScaleDen),
                      L->TopY, L->ScaleNum, L->ScaleDen);

  /* 2. Brand avatar with a lavender ring and the nickname */
  {
    sharky_i32 Ax = L->LeftX + SharkyScaleI32 (86, L->ScaleNum, L->ScaleDen);
    sharky_i32 Ay = L->TopY  + SharkyScaleI32 (76, L->ScaleNum, L->ScaleDen);
    SharkyBlitSugarImage (Fb, &gSharkySugarImageAvatar, Ax, Ay, L->ScaleNum, L->ScaleDen);
    sharky_i32 Cx = L->LeftX + SharkyScaleI32 (152, L->ScaleNum, L->ScaleDen);
    sharky_i32 Cy = L->TopY  + SharkyScaleI32 (142, L->ScaleNum, L->ScaleDen);
    sharky_i32 Ro = SharkyScaleI32 (69, L->ScaleNum, L->ScaleDen);
    sharky_i32 Rw = SharkyScaleI32 (4,  L->ScaleNum, L->ScaleDen);
    if (Ro < 2) { Ro = 2; }
    if (Rw < 1) { Rw = 1; }
    SharkySugarRRectBlend (Fb, Cx - Ro, Cy - Ro, 2 * Ro, 2 * Ro,
                           (sharky_i64)Ro << 8, 0xECE8FFu, 220u, 1u, (sharky_i64)Rw << 8);
  }
  SharkyDrawSugarGlyph (Fb, L, &gSharkySugarGlyphSugarName, 0xF5F2FFu);

  /* 3. Big Chinese title with diamond flourishes and the hardware subtitle */
  SharkyDrawSugarGlyph (Fb, L, &gSharkySugarGlyphTitle, 0xFAF7FFu);
  SharkyBlitSugarImage (Fb, &gSharkySugarImageDiamondBig,
                        L->LeftX + SharkyScaleI32 (572, L->ScaleNum, L->ScaleDen),
                        L->TopY  + SharkyScaleI32 (236, L->ScaleNum, L->ScaleDen),
                        L->ScaleNum, L->ScaleDen);
  SharkyBlitSugarImage (Fb, &gSharkySugarImageDiamondBig,
                        L->LeftX + SharkyScaleI32 (1464, L->ScaleNum, L->ScaleDen),
                        L->TopY  + SharkyScaleI32 (236, L->ScaleNum, L->ScaleDen),
                        L->ScaleNum, L->ScaleDen);
  SharkyBlitSugarImage (Fb, &gSharkySugarImageDiamondSmall,
                        L->LeftX + SharkyScaleI32 (622, L->ScaleNum, L->ScaleDen),
                        L->TopY  + SharkyScaleI32 (246, L->ScaleNum, L->ScaleDen),
                        L->ScaleNum, L->ScaleDen);
  SharkyBlitSugarImage (Fb, &gSharkySugarImageDiamondSmall,
                        L->LeftX + SharkyScaleI32 (1434, L->ScaleNum, L->ScaleDen),
                        L->TopY  + SharkyScaleI32 (246, L->ScaleNum, L->ScaleDen),
                        L->ScaleNum, L->ScaleDen);
  SharkyDrawSugarGlyph (Fb, L, &gSharkySugarGlyphSubtitle, SHARKY_COL_SUBTITLE);

  /* 4. Countdown prompt pill and keyboard hints (three-item layout) */
  if (L->ItemCount <= 3u) {
    sharky_i32 PillX = L->LeftX + SharkyScaleI32 (SHARKY_SUGAR_PILL_X, L->ScaleNum, L->ScaleDen);
    sharky_i32 PillY = L->TopY  + SharkyScaleI32 (SHARKY_SUGAR_PILL_Y, L->ScaleNum, L->ScaleDen);
    sharky_i32 PillW = SharkyScaleI32 (SHARKY_SUGAR_PILL_W, L->ScaleNum, L->ScaleDen);
    sharky_i32 PillH = SharkyScaleI32 (SHARKY_SUGAR_PILL_H, L->ScaleNum, L->ScaleDen);
    sharky_i64 PRad  = (sharky_i64)PillH << 7;
    SharkySugarRRectBlend (Fb, PillX, PillY, PillW, PillH, PRad, 0xFFFFFFu, 16u, 0u, 0);
    SharkySugarRRectBlend (Fb, PillX, PillY, PillW, PillH, PRad, 0xFFFFFFu, 90u, 1u,
                           (sharky_i64)SharkyScaleI32 (2, L->ScaleNum, L->ScaleDen) * 256);
    SharkyDrawSugarGlyph (Fb, L, &gSharkySugarGlyphPillText, 0xD6D2EEu);

    for (sharky_u32 i = 0u; i < SHARKY_SUGAR_HINT_COUNT; i++) {
      sharky_i32 Hx = L->LeftX + SharkyScaleI32 (gSharkySugarHintBoxX[i], L->ScaleNum, L->ScaleDen);
      sharky_i32 Hy = L->TopY  + SharkyScaleI32 (SHARKY_SUGAR_HINT_Y, L->ScaleNum, L->ScaleDen);
      sharky_i32 Hw = SharkyScaleI32 (gSharkySugarHintBoxW[i], L->ScaleNum, L->ScaleDen);
      sharky_i32 Hh = SharkyScaleI32 (SHARKY_SUGAR_HINT_H, L->ScaleNum, L->ScaleDen);
      sharky_i64 HRad = (sharky_i64)Hh << 7;
      SharkySugarRRectBlend (Fb, Hx, Hy, Hw, Hh, HRad, 0xFFFFFFu, 12u, 0u, 0);
      SharkySugarRRectBlend (Fb, Hx, Hy, Hw, Hh, HRad, 0xFFFFFFu, 60u, 1u,
                             (sharky_i64)SharkyScaleI32 (2, L->ScaleNum, L->ScaleDen) * 256);
    }
    SharkyDrawSugarGlyph (Fb, L, &gSharkySugarGlyphHint0, SHARKY_COL_SUBTITLE);
    SharkyDrawSugarGlyph (Fb, L, &gSharkySugarGlyphHint1, SHARKY_COL_SUBTITLE);
    SharkyDrawSugarGlyph (Fb, L, &gSharkySugarGlyphHint2, SHARKY_COL_SUBTITLE);
  }

  /* 5. Footer */
  SharkyDrawSugarGlyph (Fb, L, &gSharkySugarGlyphFooter, 0x8C86AAu);

  /* 6. Option cards */
  SharkyMenuRenderCards (Fb, L, Selected, ProgressPermille);
}

/* Backward-compatible 2-item wrapper: "Windows" (0) and "HyperOS" (1). */
static inline void
SharkyMenuRenderFull (
  const SHARKY_FB    *Fb,
  sharky_u32          Selected,
  sharky_u32          ProgressPermille,
  SHARKY_MENU_LAYOUT *OutLayout
  )
{
  static const char *const DefaultLabels[2] = { "Windows", "HyperOS" };
  SharkyMenuRenderDynamic (Fb, 2u, DefaultLabels, Selected, ProgressPermille, OutLayout);
}

#endif /* SHARKY_BOOT_MENU_H */
