import axios from 'axios';

const api = axios.create({
    baseURL: 'http://localhost:8080',
});

api.interceptors.request.use(config => {
    const token = localStorage.getItem('token');
    if (token) {
        config.headers.Authorization = `Bearer ${token}`;
    }
    return config;
});

api.interceptors.response.use(
    response => {
        // Unwrap standard Result response if applicable
        if (response.data && response.data.hasOwnProperty('success')) {
            if (!response.data.success) {
                return Promise.reject(response.data.message || 'API Error');
            }
            return response.data.data;
        }
        return response.data;
    },
    error => {
        const msg = error.response?.data?.message || error.message || 'An error occurred';
        return Promise.reject(msg);
    }
);

export default api;
