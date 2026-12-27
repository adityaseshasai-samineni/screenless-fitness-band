#ifndef STREAM_DATA_H
#define STREAM_DATA_H
extern const int stream_n;               /* samples @32 Hz */
extern const int stream_nref;            /* reference HR values (one per 2 s window start) */
extern const float stream_ref[];         /* chest-ECG HR, bpm */
extern const float stream_data[][4];     /* green PPG, ax, ay, az (g) */
#endif
