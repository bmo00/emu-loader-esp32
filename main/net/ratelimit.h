// How long GitHub wants nothing asked: without an account it answers 60 questions an hour to each address, whoever
// asks them in the house. Plain C++, tested on the PC (tests/).
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string>
#include <strings.h>

struct RateLimit {
  static constexpr uint32_t LONGEST = 60 * 60;  // seconds: the quota comes back every hour

  // A header of the answer
  void header(const char * name, const char * value) {
    if (strcasecmp(name, "x-ratelimit-remaining") == 0)
      remaining = atol(value);
    else if (strcasecmp(name, "x-ratelimit-reset") == 0)
      reset = strtoul(value, nullptr, 10);
    else if (strcasecmp(name, "retry-after") == 0)
      after = strtoul(value, nullptr, 10);
  }
  // When it can be asked again, in the seconds of `now`; 0: already. Another 403 (a repository that is blocked) has
  // quota left and is not a limit
  uint32_t until(int status, uint32_t now) const {
    bool refused = status == 403 || status == 429;
    uint32_t wait = 0;
    if (remaining == 0 && reset > now)
      wait = reset - now;
    else if (refused && after)
      wait = after;
    else if (status == 429 || (refused && remaining == 0))
      wait = 60;
    return wait ? now + (wait < LONGEST ? wait : LONGEST) : 0;
  }
  // The minutes from now to then, a part of one as a whole one; 0 when it has passed
  static int minutes(uint32_t until, uint32_t now) { return until > now ? (int)((until - now + 59) / 60) : 0; }

private:
  long remaining = -1;  // -1: not said
  uint32_t reset = 0, after = 0;
};
