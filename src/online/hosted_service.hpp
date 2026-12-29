#ifndef HEADER_HOSTED_SERVICE_HPP
#define HEADER_HOSTED_SERVICE_HPP

namespace Online
{
    /** True if there are servers for accounts, public games, news and add-ons.
     *  Without them the menus only offer what works without the internet, and
     *  the game contacts nobody outside of the local network. If this is
     *  switched on, stk_config.xml needs the addresses of the add-on server
     *  and of the stun servers. */
    constexpr bool HOSTED_SERVICE_AVAILABLE = false;
}

#endif
