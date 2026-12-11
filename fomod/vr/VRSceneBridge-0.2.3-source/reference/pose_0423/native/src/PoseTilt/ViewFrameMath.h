#pragma once
#include "TiltMath.h"
namespace viewFrame {
inline tilt::M Calibrate(tilt::M idleHead,tilt::M idleRoom){return tilt::transpose(idleHead)*idleRoom;}
inline tilt::M Desired(tilt::M animatedHead,tilt::M headToRoom,tilt::M userTurn){return animatedHead*headToRoom*userTurn;}
inline tilt::M Correction(tilt::M desired,tilt::M rawRoom){return desired*tilt::transpose(rawRoom);}
}
