/* UltraSam - V1's keys in the UltraSam menu. See Binds.h. */
#include "StdH.h"
#include "SavedSettings.h"
#include "Binds.h"
#include "SBridge.h"
#include <Engine/Base/Shell_internal.h>

namespace binds {

// Sam's key ids (Engine/Base/KeyNames.h) and Windows' key codes: the ones a menu bind can give
struct Pair { INDEX iKID, iVK; };
static const Pair _aPairs[] = {
  { 0x11, '1' }, { 0x12, '2' }, { 0x13, '3' }, { 0x14, '4' }, { 0x15, '5' }, { 0x16, '6' }, { 0x17, '7' }, { 0x18, '8' },
  { 0x19, '9' }, { 0x1A, '0' }, { 0x1B, VK_OEM_MINUS }, { 0x1C, VK_OEM_PLUS },
  { 0x20, 'Q' }, { 0x21, 'W' }, { 0x22, 'E' }, { 0x23, 'R' }, { 0x24, 'T' }, { 0x25, 'Y' }, { 0x26, 'U' }, { 0x27, 'I' },
  { 0x28, 'O' }, { 0x29, 'P' }, { 0x2A, VK_OEM_4 }, { 0x2B, VK_OEM_6 }, { 0x2C, VK_OEM_5 },
  { 0x30, 'A' }, { 0x31, 'S' }, { 0x32, 'D' }, { 0x33, 'F' }, { 0x34, 'G' }, { 0x35, 'H' }, { 0x36, 'J' }, { 0x37, 'K' },
  { 0x38, 'L' }, { 0x39, VK_OEM_1 }, { 0x3A, VK_OEM_7 },
  { 0x40, 'Z' }, { 0x41, 'X' }, { 0x42, 'C' }, { 0x43, 'V' }, { 0x44, 'B' }, { 0x45, 'N' }, { 0x46, 'M' },
  { 0x47, VK_OEM_COMMA }, { 0x48, VK_OEM_PERIOD }, { 0x49, VK_OEM_2 },
  { 0x51, VK_F1 }, { 0x52, VK_F2 }, { 0x53, VK_F3 }, { 0x54, VK_F4 }, { 0x55, VK_F5 }, { 0x56, VK_F6 }, { 0x57, VK_F7 },
  { 0x58, VK_F8 }, { 0x59, VK_F9 }, { 0x5A, VK_F10 }, { 0x5B, VK_F11 }, { 0x5C, VK_F12 },
  { 0x61, VK_OEM_3 }, { 0x63, VK_TAB }, { 0x64, VK_CAPITAL }, { 0x65, VK_RETURN }, { 0x66, VK_SPACE },
  // (Shift, Ctrl, Alt: the left one's id for either - our defaults are either's codes)
  { 0x70, VK_SHIFT }, { 0x70, VK_LSHIFT }, { 0x71, VK_RSHIFT }, { 0x72, VK_CONTROL }, { 0x72, VK_LCONTROL },
  { 0x73, VK_RCONTROL }, { 0x74, VK_MENU }, { 0x74, VK_LMENU }, { 0x75, VK_RMENU },
  { 0x80, VK_UP }, { 0x81, VK_DOWN }, { 0x82, VK_LEFT }, { 0x83, VK_RIGHT }, { 0x84, VK_INSERT }, { 0x85, VK_DELETE },
  { 0x86, VK_HOME }, { 0x87, VK_END }, { 0x88, VK_PRIOR }, { 0x89, VK_NEXT },
  { 0x90, VK_NUMPAD0 }, { 0x91, VK_NUMPAD1 }, { 0x92, VK_NUMPAD2 }, { 0x93, VK_NUMPAD3 }, { 0x94, VK_NUMPAD4 },
  { 0x95, VK_NUMPAD5 }, { 0x96, VK_NUMPAD6 }, { 0x97, VK_NUMPAD7 }, { 0x98, VK_NUMPAD8 }, { 0x99, VK_NUMPAD9 },
  { 0xC0, VK_LBUTTON }, { 0xC1, VK_RBUTTON }, { 0xC2, VK_MBUTTON }, { 0xC3, VK_XBUTTON1 }, { 0xC4, VK_XBUTTON2 },
};

INDEX KidOfVk(INDEX iVK) {
  for (size_t i = 0; i < sizeof(_aPairs) / sizeof(_aPairs[0]); i++) if (_aPairs[i].iVK == iVK) return _aPairs[i].iKID;
  return 0;
};

INDEX VkOfKid(INDEX iKID) {
  for (size_t i = 0; i < sizeof(_aPairs) / sizeof(_aPairs[0]); i++) if (_aPairs[i].iKID == iKID) return _aPairs[i].iVK;
  return 0;
};

// each bind and its key (the key's variable by its name - wherever it's declared; its address found once)
struct Bind { const char *strBind, *strKey; INDEX iBind, iBindWas, iKeyWas; BOOL bSeen; INDEX *piKey; };
static Bind _aBinds[] = {
  { "us_iBindRevolver", "us_iKeyRevolver", -1, 0, 0, FALSE },
  { "us_iBindShotgun", "us_iKeyShotgun", -1, 0, 0, FALSE },
  { "us_iBindNailgun", "us_iKeyNailgun", -1, 0, 0, FALSE },
  { "us_iBindRail", "us_iKeyRail", -1, 0, 0, FALSE },
  { "us_iBindRockets", "us_iKeyRockets", -1, 0, 0, FALSE },
  { "us_iBindVariant", "us_iKeyVariant", -1, 0, 0, FALSE },
  { "us_iBindVariant1", "us_iKeyVariant1", -1, 0, 0, FALSE },
  { "us_iBindVariant2", "us_iKeyVariant2", -1, 0, 0, FALSE },
  { "us_iBindVariant3", "us_iKeyVariant3", -1, 0, 0, FALSE },
  { "us_iBindAlt", "us_iKeyAlt", -1, 0, 0, FALSE },
  { "us_iBindPunch", "us_iKeyPunch", -1, 0, 0, FALSE },
  { "us_iBindArm", "us_iKeyArm", -1, 0, 0, FALSE },
  { "us_iBindFeedbacker", "us_iKeyFeedbacker", -1, 0, 0, FALSE },
  { "us_iBindKnuckleblaster", "us_iKeyKnuckleblaster", -1, 0, 0, FALSE },
  { "us_iBindHook", "us_iKeyHook", -1, 0, 0, FALSE },
  { "us_iBindDash", "us_iKeyDash", -1, 0, 0, FALSE },
  { "us_iBindSlide", "us_iKeySlide", -1, 0, 0, FALSE },
  // (the hit journal's mark: our PC's build alone - D-050)
};
static const INDEX CT_BINDS = sizeof(_aBinds) / sizeof(_aBinds[0]);

void Declare(void) {
  for (INDEX i = 0; i < CT_BINDS; i++) {
    savedsettings::Declare(CTString(0, "persistent user INDEX %s;", _aBinds[i].strBind), &_aBinds[i].iBind);
  }
};

// (its key's variable: the shell finds a name by going through all its symbols - twenty microseconds a look; twice a
// bind a frame was 0.44 ms of every frame, 2026-10-22 - so by its name once, then by its address)
static INDEX *KeyOf(Bind &b) {
  if (b.piKey == NULL) {
    CShellSymbol *pss = _pShell->GetSymbol(b.strKey, TRUE);
    if (pss != NULL) b.piKey = (INDEX *)pss->ss_pvValue;
  }
  return b.piKey;
};

static INDEX GetKey(Bind &b) {
  INDEX *pi = KeyOf(b);
  return pi != NULL ? *pi : _pShell->GetINDEX(b.strKey);
};

static void SetKey(Bind &b, INDEX iKey) {
  INDEX *pi = KeyOf(b);
  if (pi != NULL) *pi = iKey;
  else _pShell->SetINDEX(b.strKey, iKey);
};

void Sync(void) {
  for (INDEX i = 0; i < CT_BINDS; i++) {
    Bind &b = _aBinds[i];
    const INDEX iKey = GetKey(b);
    if (!b.bSeen) {
      // (the first look: a bind never set (-1, none saved yet) - from its key; else the key from the bind saved)
      b.bSeen = TRUE;
      if (b.iBind < 0) b.iBind = KidOfVk(iKey);
      else if (VkOfKid(b.iBind) != iKey) SetKey(b, VkOfKid(b.iBind));
      b.iBindWas = b.iBind;
      b.iKeyWas = GetKey(b);
      continue;
    }
    if (b.iBind != b.iBindWas) {
      // (the menu's: its key; a key Windows has no code for here - the mouse wheel - kept as it was)
      const INDEX iVK = VkOfKid(b.iBind);
      if (b.iBind == 0 || iVK != 0) {
        SetKey(b, iVK);
        US_LOG(SB_TAG " binds: %s now key %d\n", b.strKey, iVK);
      } else {
        CPrintF(SB_TAG " binds: that key can't be %s's (the wheel?) - kept\n", b.strKey);
        b.iBind = KidOfVk(iKey);
      }
    } else if (iKey != b.iKeyWas) {
      // (the console's: its bind)
      b.iBind = KidOfVk(iKey);
    }
    b.iBindWas = b.iBind;
    b.iKeyWas = GetKey(b);
  }
};

CTString Status(void) {
  CTString str = "binds:";
  for (INDEX i = 0; i < CT_BINDS; i++) {
    str += CTString(0, " %s %d/%d", _aBinds[i].strKey + 7, _aBinds[i].iBind, _pShell->GetINDEX(_aBinds[i].strKey));
  }
  return str;
};

}; // namespace
