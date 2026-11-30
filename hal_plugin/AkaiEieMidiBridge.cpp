#include "AkaiEieMidi.hpp"

#include <CoreAudio/AudioHardware.h>
#include <CoreMIDI/CoreMIDI.h>
#include <mach/mach_time.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

namespace
{
	constexpr AudioObjectPropertyAddress kDeviceByUID{
		kAudioHardwarePropertyTranslateUIDToDevice, kAudioObjectPropertyScopeGlobal,
		kAudioObjectPropertyElementMain};
	constexpr AudioObjectPropertyAddress kMidiInput{
		akai_eie_midi::kInputProperty, kAudioObjectPropertyScopeGlobal,
		kAudioObjectPropertyElementMain};
	constexpr AudioObjectPropertyAddress kMidiOutput{
		akai_eie_midi::kOutputProperty, kAudioObjectPropertyScopeGlobal,
		kAudioObjectPropertyElementMain};

	AudioObjectID FindDevice()
	{
		const CFStringRef uid = CFSTR("com.akai.eie.usb-09e8-0010");
		AudioObjectID device = kAudioObjectUnknown;
		UInt32 size = sizeof(device);
		if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &kDeviceByUID,
									   sizeof(uid), &uid, &size, &device) != noErr)
			return kAudioObjectUnknown;
		return device;
	}

	OSStatus SilentIO(AudioObjectID, const AudioTimeStamp *, const AudioBufferList *,
					  const AudioTimeStamp *, AudioBufferList *output,
					  const AudioTimeStamp *, void *)
	{
		for (UInt32 i = 0; output != nullptr && i < output->mNumberBuffers; ++i)
		{
			const auto &buffer = output->mBuffers[i];
			if (buffer.mData != nullptr && buffer.mDataByteSize != 0)
				std::memset(buffer.mData, 0, buffer.mDataByteSize);
		}
		return noErr;
	}

	// A standard Core Audio client keeps the shared USB interface open for MIDI
	// even when the DAW has no audio streams running.
	class DeviceSession
	{
	public:
		explicit DeviceSession(AudioObjectID device) : device_(device)
		{
			if (AudioDeviceCreateIOProcID(device_, SilentIO, nullptr, &proc_) == noErr)
				active_ = AudioDeviceStart(device_, proc_) == noErr;
		}

		~DeviceSession()
		{
			if (active_)
				AudioDeviceStop(device_, proc_);
			if (proc_ != nullptr)
				AudioDeviceDestroyIOProcID(device_, proc_);
		}

		bool Active() const { return active_; }

	private:
		AudioObjectID device_;
		AudioDeviceIOProcID proc_ = nullptr;
		bool active_ = false;
	};

	struct PendingPacket
	{
		MIDITimeStamp time;
		std::vector<Byte> bytes;
		std::size_t sent = 0;
	};

	struct Bridge
	{
		std::mutex mutex;
		std::deque<PendingPacket> pending;
		std::size_t pendingBytes = 0;
		MIDIEndpointRef source = 0;
		MIDIEndpointRef destination = 0;
		akai_eie_midi::InputParser parser;

		~Bridge()
		{
			if (destination != 0)
				MIDIEndpointDispose(destination);
			if (source != 0)
				MIDIEndpointDispose(source);
		}

		static void Receive(const MIDIPacketList *list, void *context, void *)
		{
			auto &bridge = *static_cast<Bridge *>(context);
			std::lock_guard<std::mutex> lock(bridge.mutex);
			const MIDIPacket *packet = &list->packet[0];
			for (UInt32 i = 0; i < list->numPackets; ++i)
			{
				constexpr std::size_t kMaxPendingBytes = 65536;
				if (packet->length > kMaxPendingBytes - bridge.pendingBytes)
				{
					std::fputs("AKAI EIE Pro MIDI output queue full\n", stderr);
					return;
				}
				if (packet->length != 0)
				{
					auto position = std::upper_bound(
						bridge.pending.begin(), bridge.pending.end(), packet->timeStamp,
						[](MIDITimeStamp time, const PendingPacket &queued)
						{
							return queued.sent == 0 && time < queued.time;
						});
					bridge.pending.insert(position, {packet->timeStamp,
						{packet->data, packet->data + packet->length}});
					bridge.pendingBytes += packet->length;
				}
				packet = MIDIPacketNext(packet);
			}
		}

		bool Read(AudioObjectID device)
		{
			CFDataRef data = nullptr;
			UInt32 size = sizeof(data);
			if (AudioObjectGetPropertyData(device, &kMidiInput, 0, nullptr,
										   &size, &data) != noErr || data == nullptr)
				return false;

			const auto time = mach_absolute_time();
			parser.Feed(CFDataGetBytePtr(data), CFDataGetLength(data),
				[this, time](const Byte *bytes, std::size_t count)
				{
					alignas(MIDIPacketList) Byte storage[512]{};
					auto *list = reinterpret_cast<MIDIPacketList *>(storage);
					auto *packet = MIDIPacketListInit(list);
					if (MIDIPacketListAdd(list, sizeof(storage), packet, time,
										 count, bytes) != nullptr)
						MIDIReceived(source, list);
				});
			CFRelease(data);
			return true;
		}

		void Write(AudioObjectID device)
		{
			std::lock_guard<std::mutex> lock(mutex);
			const auto now = mach_absolute_time();
			while (!pending.empty() && pending.front().time <= now)
			{
				auto &packet = pending.front();
				const auto count = std::min(akai_eie_midi::kBatchSize,
											packet.bytes.size() - packet.sent);
				CFDataRef data = CFDataCreate(nullptr, packet.bytes.data() + packet.sent, count);
				if (data == nullptr)
					return;
				const auto status = AudioObjectSetPropertyData(
					device, &kMidiOutput, 0, nullptr, sizeof(data), &data);
				CFRelease(data);
				if (status != noErr)
					return;

				packet.sent += count;
				pendingBytes -= count;
				if (packet.sent == packet.bytes.size())
					pending.pop_front();
			}
		}
	};

	void RunBridge(AudioObjectID device, MIDIClientRef client)
	{
		DeviceSession session(device);
		if (!session.Active())
			return;

		Bridge bridge;
		const auto name = CFSTR("AKAI EIE Pro MIDI");
		if (MIDISourceCreate(client, name, &bridge.source) != noErr ||
			MIDIDestinationCreate(client, name, Bridge::Receive, &bridge,
								  &bridge.destination) != noErr)
			return;

		MIDIObjectSetIntegerProperty(bridge.source, kMIDIPropertyUniqueID, 0x414b4901);
		MIDIObjectSetIntegerProperty(bridge.destination, kMIDIPropertyUniqueID, 0x414b4902);

		while (bridge.Read(device))
		{
			bridge.Write(device);
			std::this_thread::sleep_for(std::chrono::milliseconds(2));
		}
	}
}

int main()
{
	MIDIClientRef client = 0;
	const auto status = MIDIClientCreate(CFSTR("AKAI EIE Pro MIDI Bridge"),
										nullptr, nullptr, &client);
	if (status != noErr)
	{
		std::fprintf(stderr, "Could not create CoreMIDI client (%d)\n", status);
		return 1;
	}

	for (;;)
	{
		const auto device = FindDevice();
		if (device != kAudioObjectUnknown &&
			AudioObjectHasProperty(device, &kMidiInput) &&
			AudioObjectHasProperty(device, &kMidiOutput))
			RunBridge(device, client);
		std::this_thread::sleep_for(std::chrono::seconds(1));
	}
}
