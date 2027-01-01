# Let the Wii into The Arcade's server

The server only answers your own websites. The Wii says it is `wii://the-arcade`, so that name has to be on the two lists
in `realtime-worker/src/worker.js`. Nothing else changes, and the website keeps working as before.

1. Open `realtime-worker/src/worker.js` (in the `github-site` branch of your projects repository).
2. Near line 28, add `'wii://the-arcade', ` right after the `[`:

   ```js
   const ALLOWED_ORIGINS = ['wii://the-arcade', 'https://noah-and-lars.github.io', ...
   ```
3. Near line 188, do the same:

   ```js
   const ACCT_ORIGINS = ['wii://the-arcade', 'https://noah-and-lars.github.io', ...
   ```
4. In a terminal, inside `realtime-worker/`, run:

   ```bash
   npx wrangler deploy
   ```

Until then the Wii's online play, sign-in, Social and chat say "The Arcade's server isn't letting Wiis in yet." Everything else works.
