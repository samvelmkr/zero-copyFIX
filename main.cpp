#include "fix44_zero_copy.hpp"
#include "spsc_queue.hpp"

#include <string>
#include <thread>
#include <iostream>

struct QueueFixPacket {
  std::string raw_wire;
  fix44::FixMessageView view;
};

std::string make_fix44_msg(std::string_view msg_type,
                           std::string_view cl_ord_id,
                           std::string_view symbol,
                           std::string_view side,
                           std::string_view order_qty,
                           std::string_view price) {
  const char soh{fix44::kSoh};
  std::string body;
  body += "35=" + std::string(msg_type) + soh;
  body += "49=CLIENT1";
  body += soh;
  body += "56=EXCHANGE1";
  body += soh;
  body += "11=" + std::string(cl_ord_id) + soh;
  body += "55=" + std::string(symbol) + soh;
  body += "54=" + std::string(side) + soh;
  body += "38=" + std::string(order_qty) + soh;
  body += "40=2";
  body += soh; // Limit order
  body += "44=" + std::string(price) + soh;

  std::string header{"8=FIX.4.4" + std::string(1, soh) +
                     "9=" + std::to_string(body.size()) + std::string(1, soh)};
  std::string prefix{header + body};
  std::uint32_t sum{0};
  for (unsigned char c : prefix) {
    sum += c;
  }

  char chk[4];
  std::snprintf(chk, sizeof(chk), "%03u", sum % 256U);
  return prefix + "10=" + chk + soh;
}

int main() {
  SpscRingQueue<QueueFixPacket, 1024> queue;
  std::atomic<bool> done{false};

  std::thread consumer([&]() {
    QueueFixPacket pkt;
    std::size_t processed{0};
    for (;;) {
      const bool finished = done.load(std::memory_order_acquire);
      if (queue.try_pop(pkt)) {
	fix44::FixMessageView v;
	if (fix44::parse_message_zero_copy(pkt.raw_wire, v)) {
	  processed += 1;
	  if (processed <= 3 || processed % 25000 == 0) {
	    std::cout << "[consumer #" << processed << "] type=" << v.msg_type
		      << " clientOrderId=" << v.cl_ord_id
		      << " symbol=" << v.symbol
		      << " checksum=" << v.checksum_valid << "\n";
	  }
	}
        std::cout << "consumer finished. total parsed: " << processed << "\n";  
        continue;
      }
      if (finished) {
        break;
      }
      std::this_thread::yield();
    }
  });

  std::thread producer([&]() {
    constexpr int kMessages = 100000;
    for (int i{1}; i <= kMessages; i++) {
      QueueFixPacket pkt;
      pkt.raw_wire = make_fix44_msg("D", "ORD-" + std::to_string(i), "AAPL",
                                    (i % 2 == 0) ? "1" : "2", "100", "189.50");
      while (!queue.try_push(std::move(pkt))) {
        std::this_thread::yield();
      }
    }
    done.store(true, std::memory_order_release);
  });

  producer.join();
  consumer.join();

  return 0;
}
