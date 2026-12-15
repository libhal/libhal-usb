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

module hal.usb;

import std;

import hal;
import hal.util;

// Section and table numbers are those of two USB-IF specifications:
// - CDC: "Class Definitions for Communications Devices", revision 1.2
// - PSTN: "Communications Class Subclass Specification for PSTN Devices",
//   revision 1.2
namespace hal::usb::inline v1 {

cdc_serial::cdc_serial(hal::ref<steady_clock> p_clock,
                       hal::ref<bulk_out_endpoint> p_data_out,
                       hal::ref<bulk_in_endpoint> p_data_in,
                       hal::ref<interrupt_in_endpoint> p_status_in,
                       std::span<byte> p_receive_buffer)
  : m_clock(p_clock)
  , m_data_out(p_data_out)
  , m_data_in(p_data_in)
  , m_status_in(p_status_in)
  , m_receive_buffer(p_receive_buffer)
{
}

cdc_line_coding cdc_serial::line_coding() const
{
  return m_line_coding;
}

cdc_control_lines cdc_serial::control_lines() const
{
  return m_control_lines;
}

cdc_serial::descriptor_count cdc_serial::driver_write_descriptors(
  descriptor_start p_start,
  endpoint_io& p_endpoint)
{
  // The enumerator only passes the number the first time it asks for the
  // descriptors
  if (p_start.interface.has_value()) {
    m_control_interface = *p_start.interface;
  }

  constexpr u8 interface_count = 2;
  // CDC Table 4: Abstract Control Model
  constexpr u8 abstract_control_model = 0x02;
  // CDC Table 5: no class specific protocol. The other codes tell the host
  // that the port takes modem commands.
  constexpr u8 no_protocol = 0x00;
  // CDC Table 12: class specific interface descriptor
  constexpr u8 cs_interface = 0x24;
  // Highest value that is valid at full speed (16 ms) and at high speed
  constexpr u8 status_interval = 16;

  auto const control_interface = m_control_interface;
  auto const data_interface = static_cast<u8>(m_control_interface + 1U);

  // USB Interface Association Descriptor Engineering Change Notice
  auto const association = std::to_array<byte>({
    constants::interface_association_descriptor_size,  // bLength
    std::to_underlying(descriptor_type::interface_association),
    control_interface,                            // bFirstInterface
    interface_count,                              // bInterfaceCount
    std::to_underlying(class_code::cdc_control),  // bFunctionClass
    abstract_control_model,                       // bFunctionSubClass
    no_protocol,                                  // bFunctionProtocol
    0x00,                                         // iFunction: no string
  });

  auto const control_descriptor = generate_interface_descriptor({
    .interface_number = control_interface,
    .alternate_setting = 0,
    .num_endpoints = 1,
    .interface_class = class_code::cdc_control,
    .interface_subclass = abstract_control_model,
    .interface_protocol = no_protocol,
    .interface_string_index = 0,
  });

  auto const functional_descriptors = std::to_array<byte>({
    // CDC Table 15: Header
    0x05,          // bFunctionLength
    cs_interface,  // bDescriptorType
    0x00,          // bDescriptorSubtype
    0x20,          // bcdCDC: revision 1.20, low byte
    0x01,          // bcdCDC: high byte

    // PSTN Table 3: Call Management
    0x05,            // bFunctionLength
    cs_interface,    // bDescriptorType
    0x01,            // bDescriptorSubtype
    0x00,            // bmCapabilities: doesn't manage calls
    data_interface,  // bDataInterface

    // PSTN Table 4: Abstract Control Management
    0x04,          // bFunctionLength
    cs_interface,  // bDescriptorType
    0x02,          // bDescriptorSubtype
    0x02,          // bmCapabilities: line coding and control line requests

    // CDC Table 16: Union
    0x05,               // bFunctionLength
    cs_interface,       // bDescriptorType
    0x06,               // bDescriptorSubtype
    control_interface,  // bControlInterface
    data_interface,     // bSubordinateInterface0
  });

  auto const status_endpoint =
    generate_endpoint_descriptor(*m_status_in, status_interval);

  auto const data_descriptor = generate_interface_descriptor({
    .interface_number = data_interface,
    .alternate_setting = 0,
    .num_endpoints = 2,
    .interface_class = class_code::cdc_data,
    .interface_subclass = 0,
    .interface_protocol = no_protocol,
    .interface_string_index = 0,
  });

  auto const out_endpoint = generate_endpoint_descriptor(*m_data_out, 0);
  auto const in_endpoint = generate_endpoint_descriptor(*m_data_in, 0);

  mem::scatter_array<byte const, 7> const descriptors(association,
                                                      control_descriptor,
                                                      functional_descriptors,
                                                      status_endpoint,
                                                      data_descriptor,
                                                      out_endpoint,
                                                      in_endpoint);
  std::ignore = p_endpoint.write(descriptors);

  return { .interface = interface_count, .string = 0 };
}

bool cdc_serial::driver_write_string_descriptor(u8, endpoint_io&)
{
  return false;
}

bool cdc_serial::driver_handle_request(setup_packet const& p_setup,
                                       endpoint_io& p_endpoint)
{
  using request_type = setup_packet::request_type;
  using request_recipient = setup_packet::request_recipient;
  // PSTN Table 13
  constexpr u8 set_line_coding = 0x20;
  constexpr u8 get_line_coding = 0x21;
  constexpr u8 set_control_line_state = 0x22;
  // USB 2.0 Table 9-6
  constexpr u16 endpoint_halt = 0;

  if (p_setup.get_recipient() == request_recipient::endpoint) {
    auto const request = determine_standard_request(p_setup);
    return (request == standard_request_types::clear_feature) and
           (p_setup.value() == endpoint_halt) and
           clear_endpoint_halt(p_setup.index_bytes()[0]);
  }

  bool const for_this_port =
    (p_setup.get_type() == request_type::class_t) and
    (p_setup.get_recipient() == request_recipient::interface) and
    (p_setup.index() == m_control_interface);
  if (not for_this_port) {
    return false;
  }

  // The host sends these when a program opens the port
  m_write_resume_time = 0;

  switch (p_setup.request()) {
    case set_line_coding:
      return receive_line_coding(p_endpoint);
    case get_line_coding: {
      auto const length =
        std::min<usize>(p_setup.length(), m_line_coding.raw.size());
      auto const response = std::span<byte const>(m_line_coding.raw);
      std::ignore = p_endpoint.write(
        mem::scatter_span<byte const>{ response.first(length) });
      return true;
    }
    case set_control_line_state:
      m_control_lines.raw = p_setup.value();
      return true;
    default:
      return false;
  }
}

bool cdc_serial::clear_endpoint_halt(u8 p_address)
{
  if (p_address == m_data_out->info().number) {
    m_data_out->reset();
  } else if (p_address == m_data_in->info().number) {
    m_data_in->reset();
  } else if (p_address == m_status_in->info().number) {
    m_status_in->reset();
  } else {
    return false;
  }
  return true;
}

bool cdc_serial::receive_line_coding(endpoint_io& p_endpoint)
{
  using namespace std::chrono_literals;
  // The host sends the bytes right after the request, usually within the same
  // 1 ms frame or the next
  auto const deadline = hal::future_deadline(*m_clock, 10ms);

  cdc_line_coding received{};
  usize count = 0;
  while (count < received.raw.size()) {
    auto const remaining = std::span(received.raw).subspan(count);
    count += p_endpoint.read(mem::scatter_span<byte>{ remaining });
    if ((count < received.raw.size()) and (m_clock->uptime() >= deadline)) {
      return false;
    }
  }
  m_line_coding = received;
  return true;
}

void cdc_serial::driver_handle_host_event(host_event p_event)
{
  switch (p_event) {
    case host_event::reset:
      m_link = link_state::detached;
      m_control_lines = {};
      m_data_out->reset();
      m_data_in->reset();
      m_status_in->reset();
      break;
    case host_event::enumerated:
      m_link = link_state::ready;
      m_write_resume_time = 0;
      m_data_out->reset();
      m_data_in->reset();
      m_status_in->reset();
      break;
    case host_event::suspend_without_wakeup:
      if (m_link == link_state::ready) {
        m_link = link_state::suspended;
      }
      break;
    case host_event::resume:
      if (m_link == link_state::suspended) {
        m_link = link_state::ready;
      }
      break;
    default:
      break;
  }
}

cdc_serial::port::port(hal::ref<cdc_serial> p_cdc)
  : m_cdc(p_cdc)
{
}

void cdc_serial::port::driver_configure(settings const&)
{
  // USB has no serial line to configure
}

void cdc_serial::port::driver_write(mem::scatter_span<byte const> p_data)
{
  using namespace std::chrono_literals;
  // A host that reads the port asks for data at least every millisecond
  constexpr auto packet_time_limit = 10ms;
  constexpr auto pause_after_timeout = 100ms;

  auto& cdc = *m_cdc;
  bool const paused = cdc.m_clock->uptime() < cdc.m_write_resume_time;
  if ((cdc.m_link != link_state::ready) or paused or (p_data.length() == 0)) {
    return;
  }

  try {
    write_and_flush(*cdc.m_data_in, p_data, packet_time_limit);
  } catch (hal::timed_out const&) {
    cdc.m_write_resume_time =
      hal::future_deadline(*cdc.m_clock, pause_after_timeout);
  }
}

circular_span<byte const> cdc_serial::port::driver_receive_buffer()
{
  return std::span<byte const>(m_cdc->m_receive_buffer);
}

usize cdc_serial::port::driver_receive_count()
{
  auto& cdc = *m_cdc;
  // Fill the buffer from the next byte's position to its end, then from its
  // start up to that position
  auto const position = cdc.m_receive_count % cdc.m_receive_buffer.size();
  mem::scatter_array<byte, 2> const free_space(
    cdc.m_receive_buffer.subspan(position),
    cdc.m_receive_buffer.first(position));

  auto const received = cdc.m_data_out->read(free_space);
  if (received != 0) {
    cdc.m_receive_count += received;
    // A host that sends data is likely to read too
    cdc.m_write_resume_time = 0;
  }
  return cdc.m_receive_count;
}
}  // namespace hal::usb::inline v1
