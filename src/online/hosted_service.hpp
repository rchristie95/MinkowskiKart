#ifndef HEADER_HOSTED_SERVICE_HPP
#define HEADER_HOSTED_SERVICE_HPP

#ifndef SERVER_ONLY
#include "utils/string_utils.hpp"
#include "utils/translation.hpp"
#endif

namespace Online
{
    constexpr bool HOSTED_SERVICE_AVAILABLE = false;

#ifndef SERVER_ONLY
    inline irr::core::stringw hostedServiceNotice()
    {
        return _("Hosted online play is not supported at the moment. "
                 "Email %s if you would play online. "
                 "If enough players are interested, I will rent a server.",
                 "robsonchristie1995@gmail.com");
    }
#endif
}

#endif
