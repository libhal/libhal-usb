// Copyright 2026 Khalil Estell and the libhal contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//      http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

export module hal.usb:cdc_serial;

import std;

import hal;
import hal.util;

namespace hal::usb::inline v1 {

/**
 * @brief The serial line settings a host asked a CDC serial port to use
 *
 * Holds the seven bytes of the host's `SET_LINE_CODING` request. See section
 * 6.3.11 of the USB CDC PSTN Subclass specification, revision 1.2.
 */
export struct cdc_line_coding
{
  /// Number of stop bits for each frame
  enum class stop_bits_type : u8
  {
    one = 0,
    one_and_a_half = 1,
    two = 2,
  };

  /// Parity bit for each frame
  enum class parity_type : u8
  {
    none = 0,
    odd = 1,
    even = 2,
    /// The parity bit is always 1
    mark = 3,
    /// The parity bit is always 0
    space = 4,
  };

  /// @return the baud rate, in bits per second
  [[nodiscard]] constexpr u32 baud_rate() const
  {
    u32 const byte0 = raw[0];
    u32 const byte1 = raw[1];
    u32 const byte2 = raw[2];
    u32 const byte3 = raw[3];
    return byte0 | (byte1 << 8U) | (byte2 << 16U) | (byte3 << 24U);
  }

  /// @return the number of stop bits
  [[nodiscard]] constexpr stop_bits_type stop_bits() const
  {
    return static_cast<stop_bits_type>(raw[4]);
  }

  /// @return the parity setting
  [[nodiscard]] constexpr parity_type parity() const
  {
    return static_cast<parity_type>(raw[5]);
  }

  /// @return the number of data bits: 5, 6, 7, 8 or 16
  [[nodiscard]] constexpr u8 data_bits() const
  {
    return raw[6];
  }

  /// Compare values for equality
  constexpr bool operator==(cdc_line_coding const&) const = default;

  /// The bytes as the host sends them. Starts as 115200 baud, 1 stop bit, no
  /// parity and 8 data bits.
  std::array<byte, 7> raw{ 0x00, 0xC2, 0x01, 0x00, 0x00, 0x00, 0x08 };
};

/**
 * @brief The control lines a host drives on a CDC serial port
 *
 * Holds the value of the host's `SET_CONTROL_LINE_STATE` request. See section
 * 6.3.12 of the USB CDC PSTN Subclass specification, revision 1.2.
 */
export struct cdc_control_lines
{
  /**
   * @brief Data terminal ready
   *
   * Most hosts set this when a program opens the port and clear it when the
   * program closes it. Some programs never set it.
   *
   * @return true - if the host asserts the line
   */
  [[nodiscard]] constexpr bool dtr() const
  {
    constexpr auto dtr_mask = bit_mask::from<0>();
    return bit_is_set<dtr_mask>(raw);
  }

  /**
   * @brief Request to send
   *
   * @return true - if the host asserts the line
   */
  [[nodiscard]] constexpr bool rts() const
  {
    constexpr auto rts_mask = bit_mask::from<1>();
    return bit_is_set<rts_mask>(raw);
  }

  /// Compare values for equality
  constexpr bool operator==(cdc_control_lines const&) const = default;

  /// The request's value, as the host sends it
  u16 raw = 0;
};

/**
 * @brief A serial port over USB
 *
 * The host sees a USB CDC-ACM device and gives it a serial port, such as
 * `/dev/ttyACM0` on Linux, `/dev/cu.usbmodem*` on macOS or a COM port on
 * Windows, without installing a driver.
 *
 * This class is the USB side. Give it to an enumerator and call the
 * enumerator's `poll()` regularly. The host's requests are only answered
 * there. To send and receive data, construct a `cdc_serial::port` from it,
 * which is a `hal::serial`, so `hal::write()` and drivers that take a serial
 * port work with it.
 *
 * ```cpp
 * // clock, control, bulk_out, bulk_in and interrupt_in come from the MCU's
 * // library
 * std::array<hal::byte, 256> receive_buffer{};
 * hal::usb::cdc_serial cdc(
 *   clock, bulk_out, bulk_in, interrupt_in, receive_buffer);
 * hal::usb::cdc_serial::port port(cdc);
 * hal::usb::inplace_enumerator enumerator(control,
 *                                         { .manufacturer = u"libhal",
 *                                           .product = u"Serial demo",
 *                                           .serial_number = u"0001",
 *                                           .vendor_id = 0x1209,
 *                                           .product_id = 0x0001 },
 *                                         cdc);
 *
 * auto const buffer = port.receive_buffer();
 * auto read = port.receive_count();
 * while (true) {
 *   enumerator.poll();
 *
 *   auto const count = port.receive_count();
 *   for (; read != count; read++) {
 *     // Echo what the host sent
 *     std::array<hal::byte, 1> const byte{ buffer[read] };
 *     port.write({ byte });
 *   }
 * }
 * ```
 *
 * Call the port's `write()` and `receive_count()` and the enumerator's `poll()`
 * from the same context, or guard them with a lock.
 *
 * The specifications are at
 * https://www.usb.org/document-library/class-definitions-communication-devices-12
 */
export class cdc_serial final : public hal::usb::interface
{
public:
  class port;

  /**
   * @brief Construct the USB side of a serial port from its endpoints
   *
   * @param p_clock - measures how long to wait for the host. Must outlive this
   * object.
   * @param p_data_out - receives the host's data. Must outlive this object.
   * @param p_data_in - sends data to the host. Must outlive this object.
   * @param p_status_in - the CDC specification's notification endpoint, which
   * hosts expect a serial port to have. Nothing is sent through it. Must
   * outlive this object.
   * @param p_receive_buffer - holds the data received from the host. Must
   * outlive this object.
   * @pre `p_receive_buffer` is not empty.
   */
  cdc_serial(hal::ref<steady_clock> p_clock [[clang::lifetimebound]],
             hal::ref<bulk_out_endpoint> p_data_out [[clang::lifetimebound]],
             hal::ref<bulk_in_endpoint> p_data_in [[clang::lifetimebound]],
             hal::ref<interrupt_in_endpoint> p_status_in
             [[clang::lifetimebound]],
             std::span<byte> p_receive_buffer [[clang::lifetimebound]]);

  cdc_serial(cdc_serial const&) = delete;
  cdc_serial& operator=(cdc_serial const&) = delete;
  cdc_serial(cdc_serial&&) = delete;
  cdc_serial& operator=(cdc_serial&&) = delete;
  ~cdc_serial() = default;

  /**
   * @brief The serial line settings the host last asked for
   *
   * @return cdc_line_coding - the host's settings, or 115200 baud, 1 stop bit,
   * no parity and 8 data bits if it hasn't sent any
   */
  [[nodiscard]] cdc_line_coding line_coding() const;

  /**
   * @brief The control lines the host last set
   *
   * @return cdc_control_lines - the state of DTR and RTS. Both are off until
   * the host sets them and after a USB reset.
   */
  [[nodiscard]] cdc_control_lines control_lines() const;

private:
  enum class link_state : u8
  {
    /// The host hasn't configured the device
    detached,
    /// The bus is suspended, and the device may not wake the host
    suspended,
    /// The device can send data
    ready,
  };

  descriptor_count driver_write_descriptors(descriptor_start p_start,
                                            endpoint_io& p_endpoint) override;
  bool driver_write_string_descriptor(u8 p_index,
                                      endpoint_io& p_endpoint) override;
  bool driver_handle_request(setup_packet const& p_setup,
                             endpoint_io& p_endpoint) override;
  void driver_handle_host_event(host_event p_event) override;

  bool clear_endpoint_halt(u8 p_address);
  bool receive_line_coding(endpoint_io& p_endpoint);

  hal::ref<steady_clock> m_clock;
  hal::ref<bulk_out_endpoint> m_data_out;
  hal::ref<bulk_in_endpoint> m_data_in;
  hal::ref<interrupt_in_endpoint> m_status_in;
  std::span<byte> m_receive_buffer;
  usize m_receive_count = 0;
  /// Writes are dropped until the clock's uptime reaches this
  u64 m_write_resume_time = 0;
  cdc_control_lines m_control_lines{};
  cdc_line_coding m_line_coding{};
  /// Number of the first of the port's two USB interfaces
  u8 m_control_interface = 0;
  link_state m_link = link_state::detached;
};

/**
 * @brief The `hal::serial` that sends and receives a `cdc_serial`'s data
 *
 * Constructed from a `cdc_serial`, which must outlive it. The received data
 * and its count are kept there, so every port constructed from the same
 * `cdc_serial` sees the same data.
 *
 * **Receiving:** `receive_count()` copies what the host has sent into the
 * receive buffer. A single call never adds more bytes than the buffer holds.
 * While the application doesn't call it, the host waits with the rest of its
 * data. No data is lost if the application reads every new byte before it calls
 * `receive_count()` again.
 *
 * **Sending:** `write()` waits at most 10 ms for the host to take each packet.
 * If the host doesn't, because no program has the port open for example, the
 * rest of the data is dropped. Later writes are dropped too, for 100 ms or
 * until the host sends data or a request, so that a device that nobody listens
 * to isn't slowed down by each write. Data written before the host has
 * configured the device, or while the bus is suspended and the device may not
 * wake the host, is dropped right away.
 *
 * **Settings:** USB has no baud rate, so `configure()` does nothing.
 * `cdc_serial::line_coding()` returns the settings the host asked for, which a
 * USB to UART bridge can apply to its UART.
 */
class cdc_serial::port final : public hal::serial
{
public:
  /// @param p_cdc - the USB side of the serial port
  explicit port(hal::ref<cdc_serial> p_cdc [[clang::lifetimebound]]);
  port(port const&) = delete;
  port& operator=(port const&) = delete;
  port(port&&) = delete;
  port& operator=(port&&) = delete;
  ~port() = default;

private:
  void driver_configure(settings const& p_settings) override;
  void driver_write(mem::scatter_span<byte const> p_data) override;
  circular_span<byte const> driver_receive_buffer() override;
  usize driver_receive_count() override;

  hal::ref<cdc_serial> m_cdc;
};
}  // namespace hal::usb::inline v1
