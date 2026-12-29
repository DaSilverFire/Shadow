#pragma once
// Exact packed 0.5.0 bodies allowed for local reading while the owner
// decides when to update. Incoming bytes always use the current catalog.
namespace win {
struct PriorBody {
    const wchar_t *name;
    uint64_t length;
    const char *sha256;
};
inline constexpr PriorBody previousBodies[] = {
    {L"Boba", 3289243, "54369740aaaa0c40c76122a267f1f17cc7ed7cc23f0023499144fc87b2306899"},
    {L"Briar", 3398064, "4c8943d1fa3dd67067dea4e7be7b2d2f8d68034d4ed3f9171a85bab331990632"},
    {L"Chips", 3270198, "c70f918ed8f276b4c279554d2a2afc0ff9c329ed2ba09a8dd01ae4122a0f702d"},
    {L"Churro", 3330234, "7586494fdfe48f284c977a79e5b3c46f12068fce90ac49fd05350c1a3cefb947"},
    {L"Crumble", 3270938, "cd9e4d16f9b97f288a963d38abf0f4c01cc25e40f1790c10f832dfd0b83d67e3"},
    {L"Fudge", 3318435, "8a4631ce3b3eb9da2fc370287a14b582f63545321a478805bbe92feee090c2cc"},
    {L"Hazel", 3393603, "5e5498ab6365252ca514084bc7bf5e1593247d2df7e051434e4ca5374577156a"},
    {L"Mint", 3346795, "3c78b4a16749d885f20c70921c92638fbfe7b9a1a32fe2c4422bc62bae6ff371"},
    {L"Nibbles", 3280581, "d23e753f0f763ff4e5fdf54a2f8d7b86ceea64b43d7ad6d89bde39049cae243e"},
    {L"Noodle", 3336582, "7de73480c3629a96c01501d988e99d43a58aa6c8cd0560a748ef0bfa0e7eb02d"},
    {L"Pearl", 3308316, "f28aaea6548376fb8b160ecf9799b41fab7631b2d05ae9af69b5898c65bd98aa"},
    {L"Pecan", 3404726, "08388171fc744a3603e84e028bb670ae3f6fcacea08c58d2a46b237bccb06022"},
    {L"Sesame", 3280873, "cf50ca15521e9a340821e91352187942e18b4f18568b73c6e471756a308a667f"},
    {L"Smudge", 3357106, "03c02ca3acc3840e1ad1f6aedde11b5ea6bae567b01d28a75b84b40c30ad8d8d"},
    {L"Soot", 3398474, "a730af30450d7d763fbdcc8f8911f25a3f0e593b2cb9b4eb323754562aa298fa"},
    {L"Taffy", 3319583, "f728fd2d3ba52a51d3a866094f58fd1e33cb7535db83f782a5c1fc8b0107a99d"},
    {L"Toffee", 3312556, "590956cfbdfd4a87ebd7349bbebdb1379ce04267e8fb7c201a3df1d48fffdfa6"},
    {L"Wisp", 3284765, "809fab8dd722343875447b5d2e55decdb5d92a621b2e8f56b072b145fb960b28"},
};
} // namespace win
