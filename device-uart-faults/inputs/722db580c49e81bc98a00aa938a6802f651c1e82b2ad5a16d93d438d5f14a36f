// Compile the archived implementations verbatim, never patch the drivers.
#if FP_SUBJECT==0
#include "../../../host-uart-faults/drivers/stock-2.1.3/Adafruit_Fingerprint.cpp"
#elif FP_SUBJECT==1
#include "../../../host-uart-faults/drivers/pr143-c4e2795/Adafruit_Fingerprint.cpp"
#else
#include "../../method/FailSafeFingerprint.cpp"
#endif
