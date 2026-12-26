import { defineConfig } from 'astro/config';
import mdx from '@astrojs/mdx';
import starlight from '@astrojs/starlight';

export default defineConfig({
  site: 'https://brxj19.gitlab.io',
  base: '/tempo',
  integrations: [
    starlight({
      title: 'Tempo',
      description: 'Tempo documentation for the desktop chess GUI, engine host, tournament runner, and tempo-cli.',
      favicon: '/tempo/favicon.svg',
      lastUpdated: true,
      credits: true,
      social: {
        gitlab: 'https://gitlab.com/Brxj19/tempo',
      },
      customCss: [
        './src/styles/tempo-theme.css',
        './src/styles/custom.css',
      ],
      editLink: {
        baseUrl: 'https://gitlab.com/Brxj19/tempo/-/edit/main/website/',
      },
      sidebar: [
        {
          label: 'Getting Started',
          autogenerate: { directory: 'getting-started' },
        },
        {
          label: 'Desktop App',
          autogenerate: { directory: 'desktop' },
        },
        {
          label: 'Terminal App',
          autogenerate: { directory: 'terminal' },
        },
        {
          label: 'CLI',
          autogenerate: { directory: 'cli' },
        },
        {
          label: 'Reference',
          autogenerate: { directory: 'reference' },
        },
        {
          label: 'Developers',
          autogenerate: { directory: 'developers' },
        },
        {
          label: 'Project',
          autogenerate: { directory: 'project' },
        },
      ],
    }),
    mdx(),
  ],
});
