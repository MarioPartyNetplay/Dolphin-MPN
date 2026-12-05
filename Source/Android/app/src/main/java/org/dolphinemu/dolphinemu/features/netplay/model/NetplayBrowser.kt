// SPDX-License-Identifier: GPL-2.0-or-later

package org.dolphinemu.dolphinemu.features.netplay.model

import androidx.annotation.Keep

@Keep
object NetplayBrowser {
    fun listSessions(
        name: String,
        region: String,
        visibility: Int,
        hideInGame: Boolean,
    ): BrowserListResult = list(name, region, visibility, hideInGame)

    fun decryptServerId(serverId: String, password: String): String? =
        nativeDecryptServerId(serverId, password)

    @JvmStatic
    private external fun list(
        name: String,
        region: String,
        visibility: Int,
        hideInGame: Boolean,
    ): BrowserListResult

    @JvmStatic
    private external fun nativeDecryptServerId(serverId: String, password: String): String?
}
