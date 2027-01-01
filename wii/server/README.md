# Let the Wii into The Arcade's server

The server only answers your own websites. The Wii says it is `wii://the-arcade`, so that name has to be on two lists in the
server's code. Nothing else changes, and the website keeps working as before.

**Change it on Cloudflare's website, not from a repository.** On 1 January 2027 no repository had all of the live server's
code (Krillion's `/krn` route, for one, is in none of them), so deploying from one could take something away.

1. Go to https://dash.cloudflare.com, open **Workers & Pages**, then **arcade-realtime**, then **Edit code**.
2. Search for `ALLOWED_ORIGINS = [` and type `"wii://the-arcade", ` right after the `[`.
3. Search for `ACCT_ORIGINS = [` and type `"wii://the-arcade", ` right after the `[`.
4. Press **Deploy**.

If anything goes wrong, **Deployments** on the same page can go back to the version before.

Until then the Wii's online play, sign-in, Social and chat say "The Arcade's server isn't letting Wiis in yet." Everything else works.
