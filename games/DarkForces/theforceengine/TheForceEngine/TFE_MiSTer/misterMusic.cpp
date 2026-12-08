// MiSTer hybrid core: the music, see misterTfe.h
//
// iMuse plays Dark Forces' music as General MIDI. With the OSD's Music on
// MIDI (MH_MidiWanted()) it goes to the core's synthesizer or an MT32-pi;
// on the FM chip, TFE's OPL driver (Fm4Opl3Device, from iMuse's own) makes
// it, its register writes sent to the core's chip. That chip is an OPL2,
// mono: the driver's right bank is sent, its left one (the other half of
// Dark Forces' stereo instruments) left out. The sequencer steps in the audio
// thread (TFE_MidiPlayer::synthesizeMidi()), every event at its audio frame.
#include "misterTfe.h"
#include <TFE_Audio/midi.h>
#include <TFE_Audio/midiDevice.h>
#include <TFE_Audio/MidiSynth/fm4Opl3Device.h>
#include <TFE_System/system.h>
#include <mister_hybrid.h>
#include <cstring>

using namespace TFE_Audio;

namespace TFE_MiSTer
{
	static s32 s_frame = 0;	// the audio frame of the block the events are made at

	enum { NO_VALUE = 0xff };

	class MisterMidiDevice : public MidiDevice
	{
	public:
		MisterMidiDevice()
		{
			memset(m_program, NO_VALUE, sizeof(m_program));
			memset(m_controller, NO_VALUE, sizeof(m_controller));
			memset(m_bendLsb, NO_VALUE, sizeof(m_bendLsb));
			memset(m_bendMsb, NO_VALUE, sizeof(m_bendMsb));
		}
		~MisterMidiDevice() override;

		MidiDeviceType getType() override { return MIDI_TYPE_OPL3; }
		void exit() override
		{
			Fm4Opl3Device::s_writeHook = nullptr;
			m_fm.exit();
		}
		bool hasGlobalVolumeCtrl() override { return true; }
		const char* getName() override { return "MiSTer"; }

		u32  getOutputCount() override { return 1; }
		void getOutputName(s32 index, char* buffer, u32 maxLength) override { strncpy(buffer, "MiSTer", maxLength); }
		s32  getActiveOutput(void) override { return 0; }
		bool selectOutput(s32 index) override
		{
			if (!m_started)
			{
				m_started = true;
				// The chip from zero, its waveforms enabled (an OPL2 has them
				// only with bit 5 of register 1; the driver writes for an OPL3).
				MH_FMEnable(1);
				MH_FMWrite(0x01, 0x20, 0);
				Fm4Opl3Device::s_writeHook = fmWrite;
				m_fm.selectOutput(0);
				MH_MidiEnable(1);
				// A General MIDI reset: an MT32-pi keeps what the core before set.
				static const u8 c_gmReset[] = { 0x7e, 0x7f, 0x09, 0x01 };
				MH_MidiSysEx(0, c_gmReset, sizeof(c_gmReset));
				m_midi = MH_MidiWanted() != 0;
			}
			return true;
		}

		// No sound of its own: the core makes it.
		bool render(f32* buffer, u32 sampleCount) override { return false; }
		bool canRender() override { return false; }

		void message(u8 type, u8 arg1, u8 arg2) override
		{
			const u8 msgType = type & 0xf0;
			const u8 channel = type & 0x0f;
			switch (msgType)
			{
				case MID_PROGRAM_CHANGE: m_program[channel] = arg1; break;
				case MID_CONTROL_CHANGE: if (arg1 < 120) { m_controller[channel][arg1] = arg2; } break;
				case MID_PITCH_BEND: m_bendLsb[channel] = arg1; m_bendMsb[channel] = arg2; break;
			}

			const bool note = msgType == MID_NOTE_ON || msgType == MID_NOTE_OFF;
			if (m_midi)
			{
				MH_MidiEvent(s_frame, type, arg1, arg2);
			}
			// The FM driver follows the channels' settings meanwhile, to take
			// over from the MIDI at any time.
			if (!m_midi || !note)
			{
				m_fm.message(type, arg1, arg2);
			}
		}

		void message(const u8* msg, u32 len) override
		{
			message(msg[0], len > 1 ? msg[1] : 0, len > 2 ? msg[2] : 0);
		}

		void noteAllOff() override
		{
			m_fm.noteAllOff();
			if (m_midi)
			{
				for (s32 c = 0; c < MIDI_CHANNEL_COUNT; c++)
				{
					MH_MidiEvent(s_frame, MID_CONTROL_CHANGE + c, MID_ALL_NOTES_OFF, 0);
				}
			}
		}

		// TFE's music volume times 0.75 (TFE_MidiPlayer): 0.75 is the sound
		// as it comes, 32 for the core.
		void setVolume(f32 volume) override
		{
			s32 level = s32(volume * 32.0f / 0.75f + 0.5f);
			if (level > 127) { level = 127; }
			MH_FMVolume(level);
			MH_MidiVolume(level);
		}

		// Every block of audio: where the music goes now. The frames the
		// sequencer waits at the start of the block.
		u32 block(u32 frames)
		{
			const bool midi = MH_MidiWanted() != 0;
			const bool synthChanged = MH_MidiSynthChanged() != 0;
			if (midi != m_midi)
			{
				TFE_System::logWrite(LOG_MSG, "MiSTer", "Music: %s", midi ? "MIDI" : "FM chip");
				m_midi = midi;
				if (midi)
				{
					m_fm.noteAllOff();
					MH_MidiReset(0);
					resendChannels();
					m_hold = MH_MidiBacklog();
				}
				else
				{
					MH_MidiReset(0);
				}
			}
			else if (midi && synthChanged)
			{
				resendChannels();
				m_hold = MH_MidiBacklog();
			}
			// The synthesizer drops the notes before its SoundFont is loaded.
			if (m_midi && !MH_MidiReady()) { return frames; }

			const u32 hold = m_hold < frames ? m_hold : frames;
			m_hold -= hold;
			return hold;
		}

	private:
		static void fmWrite(u32 reg, u8 value)
		{
			if (reg >= 0x100) { return; }	// the left bank, and the OPL3's mode register
			if (reg >= 0xe0 && reg <= 0xf5) { value &= 0x03; }	// an OPL2 has four waveforms
			if (reg >= 0xc0 && reg <= 0xc8) { value &= 0x0f; }	// and no outputs to choose
			MH_FMWrite((s32)reg, value, s_frame);
		}

		// The song's settings of each channel, after the synthesizer lost them.
		void resendChannels()
		{
			for (s32 c = 0; c < MIDI_CHANNEL_COUNT; c++)
			{
				for (s32 cc = 0; cc < 120; cc++)
				{
					// Not the data entry and parameter numbers, which only mean
					// something in their order.
					if (cc == 6 || cc == 38 || (cc >= 96 && cc <= 101)) { continue; }
					if (m_controller[c][cc] != NO_VALUE) { MH_MidiEvent(0, MID_CONTROL_CHANGE + c, cc, m_controller[c][cc]); }
					// The program after the bank select.
					if (cc == 32 && m_program[c] != NO_VALUE) { MH_MidiEvent(0, MID_PROGRAM_CHANGE + c, m_program[c], 0); }
				}
				if (m_bendMsb[c] != NO_VALUE) { MH_MidiEvent(0, MID_PITCH_BEND + c, m_bendLsb[c], m_bendMsb[c]); }
			}
		}

		Fm4Opl3Device m_fm;
		bool m_started = false;
		bool m_midi = false;
		u32  m_hold = 0;
		u8   m_program[MIDI_CHANNEL_COUNT];
		u8   m_controller[MIDI_CHANNEL_COUNT][120];
		u8   m_bendLsb[MIDI_CHANNEL_COUNT];
		u8   m_bendMsb[MIDI_CHANNEL_COUNT];
	};

	static MisterMidiDevice* s_device = nullptr;

	MisterMidiDevice::~MisterMidiDevice()
	{
		exit();
		s_device = nullptr;
	}

	MidiDevice* createMusicDevice()
	{
		s_device = new MisterMidiDevice();
		return s_device;
	}

	u32 musicBlock(u32 frames)
	{
		return s_device ? s_device->block(frames) : 0;
	}

	void setMusicFrame(s32 frame)
	{
		s_frame = frame;
	}
}
