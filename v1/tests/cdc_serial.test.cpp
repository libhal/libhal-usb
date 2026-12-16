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

// Note: Khalil Estell has not read the tests in this file.

#include <boost/ut.hpp>

import std;

import hal;
import hal.usb;
import hal.util;
import test_util;

namespace {
using namespace std::chrono_literals;

constexpr hal::u8 data_out_address = 0x02;
constexpr hal::u8 data_in_address = 0x82;
constexpr hal::u8 status_in_address = 0x83;

/// A bulk OUT endpoint that holds what the host sent until it is read
class fake_out_endpoint final : public hal::usb::bulk_out_endpoint
{
public:
  std::vector<hal::byte> m_from_host{};
  int m_resets = 0;

private:
  [[nodiscard]] hal::usb::endpoint_info driver_info() const override
  {
    return { .size = 64, .number = data_out_address, .stalled = false };
  }

  void driver_stall(bool) override
  {
  }

  void driver_reset() override
  {
    m_resets++;
  }

  void driver_on_receive(hal::usb::receive_callback&) override
  {
  }

  void driver_clear_receive() noexcept override
  {
  }

  hal::usize driver_read(mem::scatter_span<hal::byte> p_buffer) override
  {
    hal::usize total = 0;
    for (auto const chunk : p_buffer.spans()) {
      for (auto& byte : chunk) {
        if (m_from_host.empty()) {
          return total;
        }
        byte = m_from_host.front();
        m_from_host.erase(m_from_host.begin());
        total++;
      }
    }
    return total;
  }
};

/// An IN endpoint that records writes, or times out if the host isn't reading
template<class Interface, hal::u8 address>
class fake_in_endpoint final : public Interface
{
public:
  std::vector<hal::byte> m_to_host{};
  hal::time_duration m_time_limit{};
  int m_writes = 0;
  int m_empty_writes = 0;
  int m_resets = 0;
  bool m_host_reads = true;

private:
  [[nodiscard]] hal::usb::endpoint_info driver_info() const override
  {
    return { .size = 64, .number = address, .stalled = false };
  }

  void driver_stall(bool) override
  {
  }

  void driver_reset() override
  {
    m_resets++;
  }

  void driver_write(mem::scatter_span<hal::byte const> p_data,
                    hal::time_duration p_time_limit) override
  {
    m_writes++;
    m_time_limit = p_time_limit;
    if (not m_host_reads) {
      throw hal::timed_out(this);
    }
    if (p_data.empty()) {
      m_empty_writes++;
    }
    for (auto const chunk : p_data.spans()) {
      for (auto const byte : chunk) {
        m_to_host.push_back(byte);
      }
    }
  }
};

/// The control endpoint as an interface sees it. Reads return at most
/// `m_bytes_per_read` bytes, as if the host's data arrived in pieces.
class fake_endpoint_io final : public hal::usb::endpoint_io
{
public:
  std::vector<hal::byte> m_from_host{};
  std::vector<hal::byte> m_to_host{};
  hal::usize m_bytes_per_read = 64;

private:
  hal::usize driver_read(mem::scatter_span<hal::byte> p_buffer) override
  {
    hal::usize total = 0;
    for (auto const chunk : p_buffer.spans()) {
      for (auto& byte : chunk) {
        if (m_from_host.empty() or (total == m_bytes_per_read)) {
          return total;
        }
        byte = m_from_host.front();
        m_from_host.erase(m_from_host.begin());
        total++;
      }
    }
    return total;
  }

  hal::usize driver_write(mem::scatter_span<hal::byte const> p_buffer) override
  {
    for (auto const chunk : p_buffer.spans()) {
      for (auto const byte : chunk) {
        m_to_host.push_back(byte);
      }
    }
    return p_buffer.length();
  }
};

struct test_rig
{
  test_rig()
  {
    std::ignore = cdc.write_descriptors({ .interface = 0, .string = 4 }, io);
    io.m_to_host.clear();
    cdc.handle_host_event(hal::usb::host_event::reset);
    cdc.handle_host_event(hal::usb::host_event::enumerated);
  }

  // Each reading of the clock is 1 microsecond after the last
  hal::u64 now = 0;
  hal::lambda_steady_clock<std::function<hal::hertz()>,
                           std::function<hal::u64()>>
    clock{ hal::steady_clock_lambdas<std::function<hal::hertz()>,
                                     std::function<hal::u64()>>{
      .frequency = [] { return hal::hertz{ 1'000'000, hal::hertz::unit }; },
      .uptime = [this] { return now++; },
    } };
  fake_out_endpoint data_out{};
  fake_in_endpoint<hal::usb::bulk_in_endpoint, data_in_address> data_in{};
  fake_in_endpoint<hal::usb::interrupt_in_endpoint, status_in_address>
    status_in{};
  fake_endpoint_io io{};
  std::array<hal::byte, 8> receive_buffer{};
  hal::usb::cdc_serial cdc{ clock,
                            data_out,
                            data_in,
                            status_in,
                            receive_buffer };
  hal::usb::cdc_serial::port port{ cdc };
};

constexpr hal::u64 ticks(hal::time_duration p_duration)
{
  return static_cast<hal::u64>(p_duration / 1us);
}

hal::usb::setup_packet class_request(hal::u8 p_request,
                                     bool p_device_to_host,
                                     hal::u16 p_value,
                                     hal::u16 p_interface,
                                     hal::u16 p_length)
{
  return hal::usb::setup_packet({
    .device_to_host = p_device_to_host,
    .type = hal::usb::setup_packet::request_type::class_t,
    .recipient = hal::usb::setup_packet::request_recipient::interface,
    .request = p_request,
    .value = p_value,
    .index = p_interface,
    .length = p_length,
  });
}

hal::usb::setup_packet set_line_coding(hal::u16 p_interface = 0)
{
  return class_request(0x20, false, 0, p_interface, 7);
}

hal::usb::setup_packet get_line_coding(hal::u16 p_length = 7)
{
  return class_request(0x21, true, 0, 0, p_length);
}

hal::usb::setup_packet set_control_line_state(hal::u16 p_value)
{
  return class_request(0x22, false, p_value, 0, 0);
}

hal::usb::setup_packet clear_halt(hal::u16 p_address, hal::u16 p_feature = 0)
{
  return hal::usb::setup_packet({
    .device_to_host = false,
    .type = hal::usb::setup_packet::request_type::standard,
    .recipient = hal::usb::setup_packet::request_recipient::endpoint,
    .request = 0x01,
    .value = p_feature,
    .index = p_address,
    .length = 0,
  });
}

void write_test()
{
  using namespace boost::ut;

  "write() sends the data and ends the transfer"_test = []() {
    // Setup
    test_rig rig;

    // Exercise
    hal::write(rig.port, "hello");

    // Verify
    expect(that % 5 == rig.data_in.m_to_host.size());
    expect(that % 'h' == rig.data_in.m_to_host[0]);
    expect(that % 'o' == rig.data_in.m_to_host[4]);
    expect(that % 1 == rig.data_in.m_empty_writes);
    expect(10ms == rig.data_in.m_time_limit);
    expect(that % 0 == rig.status_in.m_writes);
  };

  "write() of nothing doesn't send a packet"_test = []() {
    // Setup
    test_rig rig;

    // Exercise
    hal::write(rig.port, "");

    // Verify
    expect(that % 0 == rig.data_in.m_writes);
  };

  "write() drops data for 100 ms after the host stops reading"_test = []() {
    // Setup
    test_rig rig;
    rig.data_in.m_host_reads = false;

    // Exercise + Verify: the time out isn't reported to the caller
    expect(nothrow([&rig]() { hal::write(rig.port, "a"); }));
    expect(that % 1 == rig.data_in.m_writes);

    // Exercise + Verify: the endpoint isn't tried again right away
    hal::write(rig.port, "b");
    expect(that % 1 == rig.data_in.m_writes);

    // Exercise + Verify: the port works again without the host's help
    rig.data_in.m_host_reads = true;
    rig.now += ticks(101ms);
    hal::write(rig.port, "c");
    expect(that % 1 == rig.data_in.m_to_host.size());
    expect(that % 'c' == rig.data_in.m_to_host.back());
  };

  "A request from the host ends the pause after a time out"_test = []() {
    // Setup
    test_rig rig;
    rig.data_in.m_host_reads = false;
    hal::write(rig.port, "a");
    rig.data_in.m_host_reads = true;

    // Exercise
    expect(rig.cdc.handle_request(set_control_line_state(1), rig.io));
    hal::write(rig.port, "b");

    // Verify
    expect(that % 1 == rig.data_in.m_to_host.size());
  };

  "Data from the host ends the pause after a time out"_test = []() {
    // Setup
    test_rig rig;
    rig.data_in.m_host_reads = false;
    hal::write(rig.port, "a");
    rig.data_in.m_host_reads = true;
    rig.data_out.m_from_host = { 1 };

    // Exercise
    std::ignore = rig.port.receive_count();
    hal::write(rig.port, "b");

    // Verify
    expect(that % 1 == rig.data_in.m_to_host.size());
  };

  "write() drops data unless the host has configured the device"_test = []() {
    // Setup
    test_rig rig;
    rig.cdc.handle_host_event(hal::usb::host_event::reset);

    // Exercise + Verify
    hal::write(rig.port, "a");
    expect(that % 0 == rig.data_in.m_writes);

    // Exercise + Verify: a resume before enumeration changes nothing
    rig.cdc.handle_host_event(hal::usb::host_event::resume);
    hal::write(rig.port, "b");
    expect(that % 0 == rig.data_in.m_writes);

    // Exercise + Verify
    rig.cdc.handle_host_event(hal::usb::host_event::enumerated);
    hal::write(rig.port, "c");
    expect(that % 1 == rig.data_in.m_to_host.size());
  };

  "write() drops data while it may not wake a suspended bus"_test = []() {
    // Setup
    test_rig rig;

    // Exercise + Verify
    rig.cdc.handle_host_event(hal::usb::host_event::suspend_without_wakeup);
    hal::write(rig.port, "a");
    expect(that % 0 == rig.data_in.m_writes);

    // Exercise + Verify
    rig.cdc.handle_host_event(hal::usb::host_event::resume);
    hal::write(rig.port, "b");
    expect(that % 1 == rig.data_in.m_to_host.size());

    // Exercise + Verify
    rig.cdc.handle_host_event(hal::usb::host_event::suspend_with_wakeup);
    hal::write(rig.port, "c");
    expect(that % 2 == rig.data_in.m_to_host.size());
  };
}

void receive_test()
{
  using namespace boost::ut;

  "receive_count() copies the host's data into the buffer"_test = []() {
    // Setup
    test_rig rig;
    rig.data_out.m_from_host = { 10, 11, 12 };

    // Exercise
    auto const before = rig.receive_buffer;
    auto const count = rig.port.receive_count();
    auto const buffer = rig.port.receive_buffer();

    // Verify
    expect(that % 0 == before[0]);
    expect(that % 3 == count);
    expect(that % 8 == buffer.size());
    expect(that % 10 == buffer[0]);
    expect(that % 12 == buffer[2]);
    expect(that % 3 == rig.port.receive_count()) << "nothing new arrived";
  };

  "receive_count() wraps around the buffer and keeps counting"_test = []() {
    // Setup
    test_rig rig;
    rig.data_out.m_from_host = { 0, 1, 2, 3, 4, 5 };
    auto const before = rig.port.receive_count();

    // Exercise
    rig.data_out.m_from_host = { 6, 7, 8, 9, 10 };
    auto const count = rig.port.receive_count();

    // Verify
    expect(that % 6 == before);
    expect(that % 11 == count);
    auto const buffer = rig.port.receive_buffer();
    for (auto index = before; index != count; index++) {
      expect(that % index == hal::usize{ buffer[index] });
    }
  };

  "receive_count() leaves what doesn't fit with the host"_test = []() {
    // Setup
    test_rig rig;
    for (hal::u8 value = 0; value < 20; value++) {
      rig.data_out.m_from_host.push_back(value);
    }

    // Exercise
    std::vector<hal::byte> received{};
    auto const buffer = rig.port.receive_buffer();
    hal::usize read = 0;
    for (int calls = 0; calls < 3; calls++) {
      auto const count = rig.port.receive_count();
      expect(that % (count - read) <= buffer.size());
      for (; read != count; read++) {
        received.push_back(buffer[read]);
      }
    }

    // Verify
    expect(that % 20 == received.size());
    for (hal::usize index = 0; index < received.size(); index++) {
      expect(that % index == hal::usize{ received[index] });
    }
  };
}

void request_test()
{
  using namespace boost::ut;

  "The line coding starts as 115200 8N1"_test = []() {
    // Setup
    test_rig rig;

    // Exercise
    auto const coding = rig.cdc.line_coding();

    // Verify
    expect(that % 115200U == coding.baud_rate());
    expect(hal::usb::cdc_line_coding::stop_bits_type::one ==
           coding.stop_bits());
    expect(hal::usb::cdc_line_coding::parity_type::none == coding.parity());
    expect(that % 8 == coding.data_bits());
  };

  "SET_LINE_CODING stores settings that arrive in pieces"_test = []() {
    // Setup
    test_rig rig;
    // 1'000'000 baud, 2 stop bits, even parity, 7 data bits
    rig.io.m_from_host = { 0x40, 0x42, 0x0F, 0x00, 0x02, 0x02, 0x07 };
    rig.io.m_bytes_per_read = 3;

    // Exercise
    bool const handled = rig.cdc.handle_request(set_line_coding(), rig.io);

    // Verify
    expect(handled);
    auto const coding = rig.cdc.line_coding();
    expect(that % 1'000'000U == coding.baud_rate());
    expect(hal::usb::cdc_line_coding::stop_bits_type::two ==
           coding.stop_bits());
    expect(hal::usb::cdc_line_coding::parity_type::even == coding.parity());
    expect(that % 7 == coding.data_bits());
  };

  "SET_LINE_CODING gives up on missing data and keeps the settings"_test =
    []() {
      // Setup
      test_rig rig;
      rig.io.m_from_host = { 0x40, 0x42, 0x0F };
      auto const start = rig.now;

      // Exercise
      bool const handled = rig.cdc.handle_request(set_line_coding(), rig.io);

      // Verify
      expect(not handled);
      expect(that % 115200U == rig.cdc.line_coding().baud_rate());
      expect(that % (rig.now - start) >= ticks(10ms));
      expect(that % (rig.now - start) < ticks(11ms));
    };

  "GET_LINE_CODING sends at most what the host asked for"_test = []() {
    // Setup
    test_rig rig;

    // Exercise + Verify
    expect(rig.cdc.handle_request(get_line_coding(), rig.io));
    expect(that % 7 == rig.io.m_to_host.size());
    expect(std::ranges::equal(rig.cdc.line_coding().raw, rig.io.m_to_host));

    // Exercise + Verify
    rig.io.m_to_host.clear();
    expect(rig.cdc.handle_request(get_line_coding(4), rig.io));
    expect(that % 4 == rig.io.m_to_host.size());
  };

  "SET_CONTROL_LINE_STATE sets DTR and RTS until a reset"_test = []() {
    // Setup
    test_rig rig;
    expect(not rig.cdc.control_lines().dtr());
    expect(not rig.cdc.control_lines().rts());

    // Exercise + Verify
    expect(rig.cdc.handle_request(set_control_line_state(0b01), rig.io));
    expect(rig.cdc.control_lines().dtr());
    expect(not rig.cdc.control_lines().rts());

    // Exercise + Verify
    expect(rig.cdc.handle_request(set_control_line_state(0b10), rig.io));
    expect(not rig.cdc.control_lines().dtr());
    expect(rig.cdc.control_lines().rts());

    // Exercise + Verify
    rig.cdc.handle_host_event(hal::usb::host_event::reset);
    expect(hal::usb::cdc_control_lines{} == rig.cdc.control_lines());
  };

  "Clearing a halt resets only the endpoint it names"_test = []() {
    // Setup
    test_rig rig;
    auto const out_resets = rig.data_out.m_resets;
    auto const in_resets = rig.data_in.m_resets;
    auto const status_resets = rig.status_in.m_resets;

    // Exercise + Verify
    expect(rig.cdc.handle_request(clear_halt(data_in_address), rig.io));
    expect(that % out_resets == rig.data_out.m_resets);
    expect(that % (in_resets + 1) == rig.data_in.m_resets);
    expect(that % status_resets == rig.status_in.m_resets);

    // Exercise + Verify
    expect(rig.cdc.handle_request(clear_halt(data_out_address), rig.io));
    expect(rig.cdc.handle_request(clear_halt(status_in_address), rig.io));
    expect(that % (out_resets + 1) == rig.data_out.m_resets);
    expect(that % (status_resets + 1) == rig.status_in.m_resets);
  };

  "Requests for something else are left alone"_test = []() {
    // Setup
    test_rig rig;
    auto vendor = set_control_line_state(1);
    vendor.raw_request_bytes[0] = 0x41;

    // Exercise + Verify
    expect(not rig.cdc.handle_request(clear_halt(0x84), rig.io));
    expect(not rig.cdc.handle_request(clear_halt(data_in_address, 1), rig.io));
    expect(not rig.cdc.handle_request(set_line_coding(2), rig.io));
    expect(not rig.cdc.handle_request(vendor, rig.io));
    expect(
      not rig.cdc.handle_request(class_request(0x23, false, 0, 0, 0), rig.io))
      << "SEND_BREAK isn't listed in the descriptors";
    expect(not rig.cdc.control_lines().dtr());
    expect(not rig.cdc.write_string_descriptor(4, rig.io));
  };
}

void descriptor_test()
{
  using namespace boost::ut;

  "The descriptors are complete and use the numbers given"_test = []() {
    // Setup
    test_rig rig;
    auto const expected = std::to_array<hal::byte>({
      // Interface association: interfaces 2 and 3
      0x08,
      0x0B,
      0x02,
      0x02,
      0x02,
      0x02,
      0x00,
      0x00,
      // Control interface
      0x09,
      0x04,
      0x02,
      0x00,
      0x01,
      0x02,
      0x02,
      0x00,
      0x00,
      // Header, call management, abstract control management, union
      0x05,
      0x24,
      0x00,
      0x20,
      0x01,
      0x05,
      0x24,
      0x01,
      0x00,
      0x03,
      0x04,
      0x24,
      0x02,
      0x02,
      0x05,
      0x24,
      0x06,
      0x02,
      0x03,
      // Status endpoint: interrupt, 64 bytes
      0x07,
      0x05,
      0x83,
      0x03,
      0x40,
      0x00,
      0x10,
      // Data interface
      0x09,
      0x04,
      0x03,
      0x00,
      0x02,
      0x0A,
      0x00,
      0x00,
      0x00,
      // Data endpoints: bulk, 64 bytes
      0x07,
      0x05,
      0x02,
      0x02,
      0x40,
      0x00,
      0x00,
      0x07,
      0x05,
      0x82,
      0x02,
      0x40,
      0x00,
      0x00,
    });
    hal::usb::interface::descriptor_count const expected_count{
      .interface = 2,
      .string = 0,
    };

    // Exercise: the enumerator passes the numbers the first time only
    auto const first =
      rig.cdc.write_descriptors({ .interface = 2, .string = 4 }, rig.io);
    rig.io.m_to_host.clear();
    auto const second = rig.cdc.write_descriptors({}, rig.io);

    // Verify
    expect(expected_count == first);
    expect(expected_count == second);
    expect(std::ranges::equal(expected, rig.io.m_to_host));
    // Requests now have to name interface 2
    expect(not rig.cdc.handle_request(set_control_line_state(1), rig.io));
    expect(rig.cdc.handle_request(class_request(0x22, false, 1, 2, 0), rig.io));
  };

  "The port works behind an enumerator"_test = []() {
    // Setup
    test_rig rig;
    hal::usb::test::mock_control_endpoint control;
    hal::usb::info const info{ .manufacturer = u"Acme",
                               .product = u"Widget",
                               .serial_number = u"0001",
                               .vendor_id = 0x1234,
                               .product_id = 0x5678 };
    hal::usb::inplace_enumerator enumerator(control, info, rig.cdc);
    enumerator.poll();
    hal::usb::setup_packet const get_configuration({
      .device_to_host = true,
      .type = hal::usb::setup_packet::request_type::standard,
      .recipient = hal::usb::setup_packet::request_recipient::device,
      .request = 0x06,
      .value = 0x0200,
      .index = 0,
      .length = 255,
    });

    // Exercise
    control.reset_write_log();
    control.set_read_data(get_configuration.raw_request_bytes);
    control.queue_event(hal::usb::bus_event::setup_packet);
    enumerator.poll();

    // Verify
    auto const sent = control.written();
    expect(that % 75 == sent.size());
    expect(that % 75 == sent[2]) << "total length";
    expect(that % 2 == sent[4]) << "number of interfaces";

    // Exercise
    control.set_read_data(set_control_line_state(1).raw_request_bytes);
    control.queue_event(hal::usb::bus_event::setup_packet);
    enumerator.poll();

    // Verify
    expect(rig.cdc.control_lines().dtr());
    expect(that % 0 == control.m_stall_calls);
  };
}
}  // namespace

int main()
{
  write_test();
  receive_test();
  request_test();
  descriptor_test();
}
