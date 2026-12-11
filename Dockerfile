FROM node:20-slim

WORKDIR /app
COPY . .

ENV PORT=5000
EXPOSE 5000

CMD ["node", "web_platform/server.js"]
