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

export module hal.usb:descriptors;

import std;

import hal;

import :constants;

// TODO(#95): Device qualifer descriptor (happens between device and config)
// TODO(#96): USB 3.x Superspeed descriptors (BOS Descriptor, Device
// Capability, etc...)
// TODO(#97): Add Class, subclass, protocol descriptors

namespace hal::usb::inline v1 {

/// A type that implements `hal::usb::interface`
export template<typename T>
concept usb_interface_concept = std::derived_from<T, interface>;

/// The fields of an interface descriptor
export struct interface_descriptor_info
{
  u8 interface_number;         ///< Index of the interface, starting at 0
  u8 alternate_setting;        ///< Which alternate setting this describes
  u8 num_endpoints;            ///< Endpoints it uses, without the control one
  class_code interface_class;  ///< Class code
  u8 interface_subclass;       ///< Subclass code, defined by the class
  u8 interface_protocol;       ///< Protocol code, defined by the class
  u8 interface_string_index;   ///< Index of its string descriptor, 0 for none
};

/**
 * @brief Build the bytes of an interface descriptor
 *
 * @param p_info - the fields of the descriptor
 * @return the descriptor, as the host reads it
 */
export constexpr auto generate_interface_descriptor(
  interface_descriptor_info p_info)
{
  static constexpr u8 b_length = 0;
  static constexpr u8 b_descriptor_type = 1;
  static constexpr u8 b_interface_number = 2;
  static constexpr u8 b_alternate_setting = 3;
  static constexpr u8 b_num_endpoints = 4;
  static constexpr u8 b_interface_class = 5;
  static constexpr u8 b_interface_sub_class = 6;
  static constexpr u8 b_interface_protocol = 7;
  static constexpr u8 i_interface = 8;

  std::array<byte, constants::interface_descriptor_size> descriptor{};

  descriptor[b_length] = static_cast<byte>(descriptor.size());
  descriptor[b_descriptor_type] = static_cast<byte>(descriptor_type::interface);
  descriptor[b_interface_number] = p_info.interface_number;
  descriptor[b_alternate_setting] = p_info.alternate_setting;
  descriptor[b_num_endpoints] = p_info.num_endpoints;
  descriptor[b_interface_class] = static_cast<byte>(p_info.interface_class);
  descriptor[b_interface_sub_class] = p_info.interface_subclass;
  descriptor[b_interface_protocol] = p_info.interface_protocol;
  descriptor[i_interface] = p_info.interface_string_index;

  return descriptor;
}

// `hal::usb::endpoint` is the common base of every USB endpoint interface
// (control/in/out) but is not itself exported from the `hal` module, so
// membership is checked structurally instead of via `std::is_base_of_v`.

/// A USB endpoint: control, in or out
export template<typename T>
concept usb_endpoint_type = requires(T& t) {
  { t.info() } -> std::same_as<hal::usb::endpoint_info>;
};

/**
 * @brief Build the bytes of an endpoint descriptor
 *
 * The address and the maximum packet size come from the endpoint, and the
 * transfer type from the interface it implements.
 *
 * @param p_endpoint - the endpoint to describe
 * @param p_interval - the descriptor's `bInterval`: how often the host polls
 * an interrupt endpoint
 * @return the descriptor, as the host reads it
 */
export constexpr auto generate_endpoint_descriptor(
  usb_endpoint_type auto& p_endpoint,
  u8 p_interval)
{
  using Endpoint = std::remove_reference_t<decltype(p_endpoint)>;
  using hal::usb::bulk_in_endpoint;
  using hal::usb::bulk_out_endpoint;
  using hal::usb::interrupt_in_endpoint;
  using hal::usb::interrupt_out_endpoint;

  constexpr transfer_type type = [] {
    if constexpr (std::is_base_of_v<bulk_in_endpoint, Endpoint> or
                  std::is_base_of_v<bulk_out_endpoint, Endpoint>) {
      return transfer_type::bulk;
    } else if constexpr (std::is_base_of_v<interrupt_in_endpoint, Endpoint> or
                         std::is_base_of_v<interrupt_out_endpoint, Endpoint>) {
      return transfer_type::interrupt;
    } else {
      return transfer_type::control;
    }
  }();

  static constexpr u8 b_length = 0;
  static constexpr u8 b_descriptor_type = 1;
  static constexpr u8 b_endpoint_address = 2;
  static constexpr u8 bm_attributes = 3;
  static constexpr u8 w_max_packet_size_lo = 4;
  static constexpr u8 w_max_packet_size_hi = 5;
  static constexpr u8 b_interval = 6;

  std::array<byte, constants::endpoint_descriptor_size> descriptor{};

  auto const ep_info = p_endpoint.info();

  descriptor[b_length] = static_cast<byte>(descriptor.size());
  descriptor[b_descriptor_type] = static_cast<byte>(descriptor_type::endpoint);
  descriptor[b_endpoint_address] = ep_info.number;
  descriptor[bm_attributes] = static_cast<byte>(type);

  auto const max_packet_size_bytes = setup_packet::to_le_u16(ep_info.size);
  descriptor[w_max_packet_size_lo] = max_packet_size_bytes[0];
  descriptor[w_max_packet_size_hi] = max_packet_size_bytes[1];

  descriptor[b_interval] = p_interval;

  return descriptor;
}

}  // namespace hal::usb::inline v1
