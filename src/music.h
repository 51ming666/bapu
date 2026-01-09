/* Licence
* Company: aminuosi
* Author: 51ming.
* Version: V1.00
* Time: 2025/12/16
* Note: 音乐数据定义 - 音符和歌曲数据
*/
#ifndef __MUSIC_H
#define __MUSIC_H

#include <stdint.h>

/* 音符定义（频率Hz） */
#define NOTE_REST      0         // 休止符
#define NOTE_C3        131       // 低音C
#define NOTE_D3        147
#define NOTE_E3        165
#define NOTE_F3        175
#define NOTE_G3        196
#define NOTE_A3        220
#define NOTE_B3        247
#define NOTE_C4        262       // 中央C
#define NOTE_D4        294
#define NOTE_E4        330
#define NOTE_F4        349
#define NOTE_G4        392
#define NOTE_A4        440
#define NOTE_AS4       466       // A#4 / Bb4
#define NOTE_B4        494
#define NOTE_C5        523       // 高音C
#define NOTE_D5        587
#define NOTE_E5        659
#define NOTE_F5        698
#define NOTE_G5        784
#define NOTE_A5        880
#define NOTE_B5        988
#define NOTE_C6        1047      // 更高音C

/* 音符升高或降低 */
#define NOTE_SHARP(note)    ((note) * 1.05946)  // 升高半音
#define NOTE_FLAT(note)     ((note) / 1.05946)  // 降低半音

/* 时值定义（基于120BPM，1拍=500ms） */
#define WHOLE_NOTE       2000    // 全音符 = 4拍
#define HALF_NOTE        1000    // 二分音符 = 2拍
#define QUARTER_NOTE     500     // 四分音符 = 1拍
#define EIGHTH_NOTE      250     // 八分音符 = 1/2拍
#define SIXTEENTH_NOTE   125     // 十六分音符 = 1/4拍
#define DOTTED_NOTE(note) ((note) * 3 / 2)  // 附点音符

/* 音符结构 */
typedef struct {
    uint16_t frequency;      // 频率（Hz）
    uint16_t duration;       // 时长（ms）
} music_note_t;

/* 歌曲结构 */
typedef struct {
    const music_note_t* notes;   // 音符数组
    uint16_t length;             // 音符数量
    uint16_t tempo;              // BPM（每分钟拍数）
    const char* name;            // 歌曲名称
} music_song_t;

/* 内置歌曲声明 */
extern const music_song_t song_twinkle;     // 小星星
extern const music_song_t song_birthday;     // 生日快乐
extern const music_song_t song_ode;          // 欢乐颂
extern const music_song_t song_mary;         // 玛丽有只小羊羔

/* 便利宏 - 简化歌曲定义 */
#define NOTE(n, d)        {NOTE_##n, (d)}
#define REST(d)           {NOTE_REST, (d)}
#define END_SONG          {NOTE_REST, 0}

#endif /* __MUSIC_H */
