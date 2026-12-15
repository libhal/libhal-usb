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

export module hal.usb:endpoints;

import std;

import hal;

namespace hal::usb::inline v1 {

/**
 * @brief Send data to the host through the control endpoint
 *
 * Data that doesn't fill a packet stays in the endpoint until a later write
 * fills it. `write_and_flush()` sends it right away.
 *
 * @param p_endpoint - the endpoint to write to
 * @param p_data_out - the buffers to send, in order
 * @param p_time_limit - how long to wait for the host to take each packet
 * @throws hal::timed_out - if the host doesn't take a packet in time
 */
export void write(control_endpoint& p_endpoint,
                  mem::scatter_span<hal::byte const> p_data_out,
                  time_duration p_time_limit)
{
  p_endpoint.write(p_data_out, p_time_limit);
}

/**
 * @brief Send data to the host through the control endpoint, up to the last
 * byte
 *
 * Also sends a last packet that isn't full, or a zero-length packet if the
 * data ended with a full one.
 *
 * @param p_endpoint - the endpoint to write to
 * @param p_data_out - the buffers to send, in order
 * @param p_time_limit - how long to wait for the host to take each packet
 * @throws hal::timed_out - if the host doesn't take a packet in time
 */
export void write_and_flush(control_endpoint& p_endpoint,
                            mem::scatter_span<hal::byte const> p_data_out,
                            time_duration p_time_limit)
{
  p_endpoint.write(p_data_out, p_time_limit);
  p_endpoint.write({}, p_time_limit);
}

/**
 * @brief Send data to the host through the control endpoint
 *
 * Data that doesn't fill a packet stays in the endpoint until a later write
 * fills it. `write_and_flush()` sends it right away.
 *
 * @param p_endpoint - the endpoint to write to
 * @param p_data_out - the bytes to send
 * @param p_time_limit - how long to wait for the host to take each packet
 * @throws hal::timed_out - if the host doesn't take a packet in time
 */
export void write(control_endpoint& p_endpoint,
                  std::span<hal::byte const> p_data_out,
                  time_duration p_time_limit)
{
  p_endpoint.write(mem::scatter_span<hal::byte const>{ p_data_out },
                   p_time_limit);
}

/**
 * @brief Send data to the host through the control endpoint, up to the last
 * byte
 *
 * Also sends a last packet that isn't full, or a zero-length packet if the
 * data ended with a full one.
 *
 * @param p_endpoint - the endpoint to write to
 * @param p_data_out - the bytes to send
 * @param p_time_limit - how long to wait for the host to take each packet
 * @throws hal::timed_out - if the host doesn't take a packet in time
 */
export void write_and_flush(control_endpoint& p_endpoint,
                            std::span<hal::byte const> p_data_out,
                            time_duration p_time_limit)
{
  p_endpoint.write(mem::scatter_span<hal::byte const>{ p_data_out },
                   p_time_limit);
  p_endpoint.write({}, p_time_limit);
}

/**
 * @brief Send data to the host through an IN endpoint
 *
 * Data that doesn't fill a packet stays in the endpoint until a later write
 * fills it. `write_and_flush()` sends it right away.
 *
 * @param p_endpoint - the endpoint to write to
 * @param p_data_out - the buffers to send, in order
 * @param p_time_limit - how long to wait for the host to take each packet
 * @throws hal::timed_out - if the host doesn't take a packet in time
 */
export void write(in_endpoint& p_endpoint,
                  mem::scatter_span<hal::byte const> p_data_out,
                  time_duration p_time_limit)
{
  p_endpoint.write(p_data_out, p_time_limit);
}

/**
 * @brief Send data to the host through an IN endpoint, up to the last byte
 *
 * Also sends a last packet that isn't full, or a zero-length packet if the
 * data ended with a full one.
 *
 * @param p_endpoint - the endpoint to write to
 * @param p_data_out - the buffers to send, in order
 * @param p_time_limit - how long to wait for the host to take each packet
 * @throws hal::timed_out - if the host doesn't take a packet in time
 */
export void write_and_flush(in_endpoint& p_endpoint,
                            mem::scatter_span<hal::byte const> p_data_out,
                            time_duration p_time_limit)
{
  p_endpoint.write(p_data_out, p_time_limit);
  p_endpoint.write({}, p_time_limit);
}

/**
 * @brief Send data to the host through an IN endpoint
 *
 * Data that doesn't fill a packet stays in the endpoint until a later write
 * fills it. `write_and_flush()` sends it right away.
 *
 * @param p_endpoint - the endpoint to write to
 * @param p_data_out - the bytes to send
 * @param p_time_limit - how long to wait for the host to take each packet
 * @throws hal::timed_out - if the host doesn't take a packet in time
 */
export void write(in_endpoint& p_endpoint,
                  std::span<hal::byte const> p_data_out,
                  time_duration p_time_limit)
{
  p_endpoint.write(mem::scatter_span<hal::byte const>{ p_data_out },
                   p_time_limit);
}

/**
 * @brief Send data to the host through an IN endpoint, up to the last byte
 *
 * Also sends a last packet that isn't full, or a zero-length packet if the
 * data ended with a full one.
 *
 * @param p_endpoint - the endpoint to write to
 * @param p_data_out - the bytes to send
 * @param p_time_limit - how long to wait for the host to take each packet
 * @throws hal::timed_out - if the host doesn't take a packet in time
 */
export void write_and_flush(in_endpoint& p_endpoint,
                            std::span<hal::byte const> p_data_out,
                            time_duration p_time_limit)
{
  p_endpoint.write(mem::scatter_span<hal::byte const>{ p_data_out },
                   p_time_limit);
  p_endpoint.write({}, p_time_limit);
}

/**
 * @brief Send data to the host through an IN endpoint
 *
 * Data that doesn't fill a packet stays in the endpoint until a later write
 * fills it. `write_and_flush()` sends it right away.
 *
 * @param p_endpoint - the endpoint to write to
 * @param p_time_limit - how long to wait for the host to take each packet
 * @param p_data_out - the buffers to send, in order
 * @throws hal::timed_out - if the host doesn't take a packet in time
 */
export void write(in_endpoint& p_endpoint,
                  time_duration p_time_limit,
                  mem::spanable auto... p_data_out)
{
  mem::scatter_array<hal::byte const, sizeof...(p_data_out)> const data{
    p_data_out...
  };
  p_endpoint.write(data, p_time_limit);
}

/**
 * @brief Send data to the host through an IN endpoint, up to the last byte
 *
 * Also sends a last packet that isn't full, or a zero-length packet if the
 * data ended with a full one.
 *
 * @param p_endpoint - the endpoint to write to
 * @param p_time_limit - how long to wait for the host to take each packet
 * @param p_data_out - the buffers to send, in order
 * @throws hal::timed_out - if the host doesn't take a packet in time
 */
export void write_and_flush(in_endpoint& p_endpoint,
                            time_duration p_time_limit,
                            mem::spanable auto... p_data_out)
{
  mem::scatter_array<hal::byte const, sizeof...(p_data_out)> const data{
    p_data_out...
  };
  p_endpoint.write(data, p_time_limit);
  p_endpoint.write({}, p_time_limit);
}

/**
 * @brief Read data that the host sent to an OUT endpoint
 *
 * @param p_endpoint - the endpoint to read from
 * @param p_data_in - the buffers to fill, in order
 * @return the number of bytes read
 */
export hal::usize read(out_endpoint& p_endpoint,
                       mem::scatter_span<hal::byte> p_data_in)
{
  return p_endpoint.read(p_data_in);
}

/**
 * @brief Read data that the host sent to an OUT endpoint
 *
 * @param p_endpoint - the endpoint to read from
 * @param p_data_in - the buffer to fill
 * @return the number of bytes read
 */
export hal::usize read(out_endpoint& p_endpoint, std::span<hal::byte> p_data_in)
{
  return p_endpoint.read(mem::scatter_span<hal::byte>{ p_data_in });
}

/**
 * @brief Read data that the host sent to the control endpoint
 *
 * @param p_endpoint - the endpoint to read from
 * @param p_data_in - the buffers to fill, in order
 * @return the number of bytes read
 */
export hal::usize read(control_endpoint& p_endpoint,
                       mem::scatter_span<hal::byte> p_data_in)
{
  return p_endpoint.read(p_data_in);
}

/**
 * @brief Read data that the host sent to the control endpoint
 *
 * @param p_endpoint - the endpoint to read from
 * @param p_data_in - the buffer to fill
 * @return the number of bytes read
 */
export hal::usize read(control_endpoint& p_endpoint,
                       std::span<hal::byte> p_data_in)
{
  return p_endpoint.read(mem::scatter_span<hal::byte>{ p_data_in });
}

}  // namespace hal::usb::inline v1
