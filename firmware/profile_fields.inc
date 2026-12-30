// micGain and wake are reserved for storing compatible v1.5 profiles. Neither is used in v2.
// Name, default, minimum, maximum. Append fields only and bump the schema on disk.
PIP_FIELD(contrast, 127, 12, 255)
PIP_FIELD(flip, 0, 0, 1)
PIP_FIELD(address, 0, 0, 2)
PIP_FIELD(micGain, 100, 25, 250)
PIP_FIELD(volumeLimit, 100, 10, 100)
PIP_FIELD(shake, 9000, 3000, 24000)
PIP_FIELD(stroke, 350, 250, 750)
PIP_FIELD(swipe, 370, 150, 700)
PIP_FIELD(nap, 90, 15, 3600)
PIP_FIELD(effects, 1, 0, 1)
PIP_FIELD(wake, 65, 40, 85)
