#ifndef HEADER_HOSTED_SERVICE_HPP
#define HEADER_HOSTED_SERVICE_HPP

#include "utils/string_utils.hpp"
#include "utils/translation.hpp"

namespace Online
{
    constexpr bool HOSTED_SERVICE_AVAILABLE = false;

    inline irr::core::stringw hostedServiceNotice()
    {
        return _("Hosted online play is not supported at the moment. "
                 "Email %s if you would play online. "
                 "If enough players are interested, I will rent a server.",
                 "robsonchristie1995@gmail.com");
    }
}

#endif
