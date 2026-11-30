#ifndef AKAI_EIE_MIDI_HPP
#define AKAI_EIE_MIDI_HPP

#include <array>
#include <cstddef>
#include <cstdint>

namespace akai_eie_midi
{
	constexpr std::uint32_t kInputProperty = 0x656d696e;  // emin
	constexpr std::uint32_t kOutputProperty = 0x656d6f75; // emou
	constexpr std::size_t kBatchSize = 256;
	constexpr std::size_t kFrameBytes = 9;
	constexpr std::size_t kOutputBytesPerFrame = 3;
	constexpr std::uint8_t kPadding = 0xfd;

	inline std::size_t DecodeInput(const std::uint8_t *usb, std::size_t size,
								   std::uint8_t *midi) noexcept
	{
		std::size_t count = 0;
		for (std::size_t i = 0; i < size; ++i)
		{
			if (usb[i] != kPadding)
				midi[count++] = usb[i];
		}
		return count;
	}

	inline void PadOutput(std::array<std::uint8_t, kFrameBytes> &frame,
						  std::size_t count) noexcept
	{
		for (auto i = count; i < frame.size() - 1; ++i)
			frame[i] = kPadding;
		frame.back() = 0xe0;
	}

	// Reassemble short messages and expand running status across USB reads.
	// CoreMIDI accepts fragments of SysEx with F0 and F7 at the stream boundaries.
	class InputParser
	{
	public:
		template <typename Emit>
		void Feed(const std::uint8_t *data, std::size_t size, Emit emit)
		{
			for (std::size_t i = 0; i < size; ++i)
			{
				const auto byte = data[i];
				if (byte >= 0xf8)
				{
					FlushSysEx(emit);
					emit(&byte, 1);
					continue;
				}

				if (inSysEx_ && (byte < 0x80 || byte == 0xf7))
				{
					sysEx_[sysExSize_++] = byte;
					inSysEx_ = byte != 0xf7;
					if (!inSysEx_ || sysExSize_ == sysEx_.size())
						FlushSysEx(emit);
					continue;
				}

				if (byte >= 0x80)
				{
					if (inSysEx_)
					{
						sysEx_[sysExSize_++] = 0xf7;
						FlushSysEx(emit);
						inSysEx_ = false;
					}
					used_ = 0;
					status_ = byte;
					if (byte == 0xf0)
					{
						inSysEx_ = true;
						sysEx_[sysExSize_++] = byte;
						status_ = 0;
					}
					else
					{
						needed_ = MessageLength(byte);
						if (needed_ == 1)
						{
							emit(&byte, 1);
							status_ = 0;
						}
					}
					continue;
				}

				if (status_ == 0)
					continue;
				if (used_ == 0)
					message_[used_++] = status_;
				message_[used_++] = byte;
				if (used_ == needed_)
				{
					emit(message_.data(), used_);
					used_ = 0;
					if (status_ >= 0xf0)
						status_ = 0;
				}
			}
		}

	private:
		static std::size_t MessageLength(std::uint8_t status) noexcept
		{
			if (status < 0xf0)
				return (status & 0xe0) == 0xc0 ? 2 : 3;
			switch (status)
			{
			case 0xf1:
			case 0xf3:
				return 2;
			case 0xf2:
				return 3;
			default:
				return 1;
			}
		}

		template <typename Emit>
		void FlushSysEx(Emit emit)
		{
			if (sysExSize_ != 0)
				emit(sysEx_.data(), sysExSize_);
			sysExSize_ = 0;
		}

		std::array<std::uint8_t, 3> message_{};
		std::array<std::uint8_t, kBatchSize> sysEx_{};
		std::size_t sysExSize_ = 0;
		std::size_t used_ = 0;
		std::size_t needed_ = 0;
		std::uint8_t status_ = 0;
		bool inSysEx_ = false;
	};

	// Fixed capacity so the USB worker never allocates while servicing audio.
	class ByteQueue
	{
	public:
		bool Push(const std::uint8_t *bytes, std::size_t count) noexcept
		{
			if (count > buffer_.size() - size_)
				return false;
			for (std::size_t i = 0; i < count; ++i)
				buffer_[(head_ + size_ + i) % buffer_.size()] = bytes[i];
			size_ += count;
			return true;
		}

		std::size_t Peek(std::uint8_t *bytes, std::size_t capacity) const noexcept
		{
			const auto count = capacity < size_ ? capacity : size_;
			for (std::size_t i = 0; i < count; ++i)
				bytes[i] = buffer_[(head_ + i) % buffer_.size()];
			return count;
		}

		void Consume(std::size_t count) noexcept
		{
			head_ = (head_ + count) % buffer_.size();
			size_ -= count;
		}

		void Clear() noexcept { head_ = size_ = 0; }

	private:
		std::array<std::uint8_t, 4096> buffer_{};
		std::size_t head_ = 0;
		std::size_t size_ = 0;
	};
}

#endif
