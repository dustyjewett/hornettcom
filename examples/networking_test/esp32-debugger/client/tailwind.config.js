/** @type {import('tailwindcss').Config} */
export default {
  content: [
    "./index.html",
    "./src/**/*.{js,ts,jsx,tsx}",
  ],
  theme: {
    extend: {
      colors: {
        'esp32-blue': '#1e3a8a',
        'esp32-green': '#059669',
        'esp32-orange': '#ea580c',
        'esp32-red': '#dc2626',
      }
    },
  },
  plugins: [],
}