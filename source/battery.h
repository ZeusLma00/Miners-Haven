// Battery meter: "87%" and a little battery, for the title and pause screens.
#pragma once
void batteryInit(void);                        // once at startup
void batteryExit(void);
void batteryDraw(float right, float y);        // right = its right edge; about 17 px tall. Reads the battery every 2 s
