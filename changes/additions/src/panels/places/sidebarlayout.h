// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

namespace WinixExplorerSidebar
{
// Keep the leading gutter inside the viewport so the chevron can precede the
// outdented label. Section headings move eight pixels inward; ordinary items
// follow by six, placing them two pixels closer to the leading edge.
inline constexpr int ItemLeadingMargin = 26;
inline constexpr int GroupOutdent = 6;
inline constexpr int GroupLabelInset = ItemLeadingMargin - GroupOutdent + 6;
inline constexpr int GroupChevronInset = GroupLabelInset - 10;
}
