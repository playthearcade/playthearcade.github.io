# Let the Wii into The Arcade's server

The server only answers your own websites. The Wii says it is `wii://the-arcade`, so that name has to be on two lists in the
server's code. Nothing else changes, and the website keeps working as before.

**Use the private `arcade-realtime` repository.** The `realtime-worker/` folder in the projects repository is an old copy:
deploying that one would put an old server online and could break chat, accounts and online games.

1. In `arcade-realtime`, open the server's `worker.js` and find the line that starts with `const ALLOWED_ORIGINS = [`.
   Add `'wii://the-arcade', ` right after the `[`.
2. Do the same on the line that starts with `const ACCT_ORIGINS = [`.
3. Deploy it from the `arcade-realtime` folder (a push to its `main` branch also does this if its Cloudflare secrets are set):

   ```bash
   npx wrangler deploy --config wrangler.toml
   ```

Until then the Wii's online play, sign-in, Social and chat say "The Arcade's server isn't letting Wiis in yet." Everything else works.
